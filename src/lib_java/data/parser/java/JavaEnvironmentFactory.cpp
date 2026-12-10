#include "JavaEnvironmentFactory.h"

#include "ApplicationSettings.h"
#include "JavaEnvironment.h"
#include "logging.h"

namespace
{

template <typename Ret, typename... Args>
std::function<Ret(Args...)> loadFunctionFromLibrary(boost::dll::shared_library *sharedLibrary,
	const FilePath& libraryPath, const std::string& functionName, std::string *errorString)
{
	try {
		sharedLibrary->load(libraryPath.getPath());
	}
	catch (const boost::dll::fs::system_error &systemError) {
		*errorString = "Cannot load library '" + libraryPath.str() + "': " + systemError.what();
		return nullptr;
	}
	try {
		std::function<Ret(Args...)> functionId = sharedLibrary->get<Ret(Args...)>(functionName);
		return functionId;
	}
	catch (const boost::dll::fs::system_error &systemError) {
		*errorString = "Cannot get symbol '" + functionName + "' from library '" + libraryPath.str() + "': " + systemError.what();
		return nullptr;
	}
}

}

boost::dll::shared_library JavaEnvironmentFactory::s_jvmLibrary;
std::shared_ptr<JavaEnvironmentFactory> JavaEnvironmentFactory::s_instance;
std::string JavaEnvironmentFactory::s_classPath;

void JavaEnvironmentFactory::createInstance(const std::string &classPath, std::string *errorString)
{
	if (s_instance)
	{
		if (classPath == s_classPath)
		{
			return;
		}
		else
		{
			LOG_ERROR("java classpath cannot be changed!");
			// todo: implement destroying the old factory instance and create a new one.
			// may be not so easy... there can only be one java env per process (which can never be
			// destroyed) -.-
			return;
		}
	}
	s_classPath = classPath;

	const FilePath javaPath = ApplicationSettings::getInstance()->getJavaPath();
	if (javaPath.empty())
	{
		*errorString = "No Java Path provided in preferences.";
		return;
	}

	std::function createInstanceFunction = loadFunctionFromLibrary<jint, JavaVM**, void**, void*>(&s_jvmLibrary, javaPath, "JNI_CreateJavaVM", errorString);
	if (!createInstanceFunction && !errorString->empty())
	{
		return;
	}

	std::vector<JavaVMOption> jvmOptions;

	const std::string classPathOption = "-Djava.class.path=" + classPath;
	jvmOptions.push_back({ .optionString = const_cast<char*>(classPathOption.c_str()) });
	jvmOptions.push_back({ .optionString = const_cast<char*>("-Xms64m") });

	// Prevent JVM warning:
	// - A restricted method in java.lang.System has been called
	// - java.lang.System::load has been called by ... in an unnamed module ...
	// - Use --enable-native-access=ALL-UNNAMED to avoid a warning for callers in this module
	// - Restricted methods will be blocked in a future release unless native access is enabled
	// See https://docs.oracle.com/en/java/javase/24/core/restricted-methods.html for further details.
	jvmOptions.push_back({ .optionString = const_cast<char*>("--enable-native-access=ALL-UNNAMED") });

	/*
	// Allow attaching a debugger (default Eclipse port):
	// Note when it fails, it will print error messages to stderr.
	jvmOptions.push_back({ .optionString = const_cast<char*>("-agentlib:jdwp=transport=dt_socket,server=y,suspend=y,address=*:8000") });
	*/

	/* Helpful when analyzing JNI problems:
	jvmOptions.push_back({ .optionString = const_cast<char*>("-Xcheck:jni") });
	jvmOptions.push_back({ .optionString = const_cast<char*>("-verbose:jni") });
	*/

	/*
	// This code would prevent JVM calling exit/abort, but it doesn't help when '-agentlib' fails.
	// https://docs.oracle.com/en/java/javase/11/docs/specs/jni/invocation.html#jni_createjavavm
	jvmOptions.push_back({ .optionString = const_cast<char*>("exit"), .extraInfo = reinterpret_cast<void*>(jvmExitHook) });
	jvmOptions.push_back({ .optionString = const_cast<char*>("abort"), .extraInfo = reinterpret_cast<void*>(jvmAbortHook) });
	*/

	/*
	// Use these options to enable profiling in VisualVM
	jvmOptions.push_back({ const_cast<char*>("-Dcom.sun.management.jmxremote") });
	jvmOptions.push_back({ const_cast<char*>("-Dcom.sun.management.jmxremote.port=9010") });
	jvmOptions.push_back({ const_cast<char*>("-Dcom.sun.management.jmxremote.local.only=false") });
	jvmOptions.push_back({ const_cast<char*>("-Dcom.sun.management.jmxremote.authenticate=false") });
	jvmOptions.push_back({ const_cast<char*>("-Dcom.sun.management.jmxremote.ssl=false") });
	*/
	JavaVMInitArgs jvmInitArgs
	{
		.version = JNI_VERSION_1_8,
		.nOptions = static_cast<jint>(jvmOptions.size()),
		.options = jvmOptions.data(),
		.ignoreUnrecognized = JNI_FALSE // invalid options make the JVM init fail
	};
	JavaVM* jvm = nullptr; // Pointer to the JVM (Java Virtual Machine)
	JNIEnv* env = nullptr; // Pointer to native interface
	jint rc = createInstanceFunction(&jvm, reinterpret_cast<void**>(&env), &jvmInitArgs);

	if (rc != JNI_OK)
	{
		if (rc == JNI_EVERSION)
		{
			*errorString = "JVM is outdated and doesn't meet requirements";
		}
		else if (rc == JNI_ENOMEM)
		{
			*errorString = "not enough memory for JVM";
		}
		else if (rc == JNI_EINVAL)
		{
			*errorString = "invalid argument for launching JVM";
		}
		else if (rc == JNI_EEXIST)
		{
			*errorString = "the process can only launch one JVM an not more";
		}
		else
		{
			*errorString = "could not create the JVM instance (error code " + std::to_string(rc) + ")";
		}
	}
	else
	{
		jvm->DetachCurrentThread();
		s_instance = std::shared_ptr<JavaEnvironmentFactory>(new JavaEnvironmentFactory(jvm));
	}
}

std::shared_ptr<JavaEnvironmentFactory> JavaEnvironmentFactory::getInstance()
{
	return s_instance;
}

JavaEnvironmentFactory::~JavaEnvironmentFactory()
{
	// todo: what if there are threads running using the jvm?? log something!
	m_jvm->DestroyJavaVM();
}

std::shared_ptr<JavaEnvironment> JavaEnvironmentFactory::createEnvironment()
{
	JNIEnv *env = aidkit::concurrent::access([jvm = m_jvm](auto &threadIdToEnvAndUserCount)
	{
		const std::thread::id currentThreadId = std::this_thread::get_id();

		auto it = threadIdToEnvAndUserCount.find(currentThreadId);
		if (it != threadIdToEnvAndUserCount.end())
		{
			return it->second.first;
		}
		else
		{
			JNIEnv *env = nullptr;
			jvm->AttachCurrentThread(reinterpret_cast<void**>(&env), nullptr);
			threadIdToEnvAndUserCount.insert(std::pair(currentThreadId, std::pair(env, 0)));

			return env;
		}
	}, m_threadIdToEnvAndUserCount);

	return std::shared_ptr<JavaEnvironment>(new JavaEnvironment(m_jvm, env));
}


JavaEnvironmentFactory::JavaEnvironmentFactory(JavaVM* jvm)
	: m_jvm(jvm)
{
}

void JavaEnvironmentFactory::registerEnvironment()
{
	aidkit::concurrent::access([](auto &threadIdToEnvAndUserCount)
	{
		const std::thread::id currentThreadId = std::this_thread::get_id();

		auto it = threadIdToEnvAndUserCount.find(currentThreadId);
		if (it != threadIdToEnvAndUserCount.end())
		{
			it->second.second++;
		}
		else
		{
			LOG_ERROR("something went horribly wrong while registering a java environment");
		}
	}, m_threadIdToEnvAndUserCount);
}

void JavaEnvironmentFactory::unregisterEnvironment()
{
	aidkit::concurrent::access([jvm = m_jvm](auto &threadIdToEnvAndUserCount)
	{
		const std::thread::id currentThreadId = std::this_thread::get_id();

		auto it = threadIdToEnvAndUserCount.find(currentThreadId);
		if (it != threadIdToEnvAndUserCount.end())
		{
			it->second.second--;
			if (it->second.second == 0)
			{	 // TODO: currently this happens quite often. do something about that.
				jvm->DetachCurrentThread();
				threadIdToEnvAndUserCount.erase(it);
			}
		}
		else
		{
			LOG_ERROR("something went horribly wrong while unregistering a java environment");
		}
	}, m_threadIdToEnvAndUserCount);
}
