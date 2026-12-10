#ifndef JAVA_ENVIRONMENT_H
#define JAVA_ENVIRONMENT_H

#include <jni.h>
#include <string>
#include <vector>

class JavaEnvironmentFactory;

class JavaEnvironment
{
public:
	struct NativeMethod
	{
		std::string name;
		std::string signature;
		void* function;
	};

	~JavaEnvironment();
	bool callStaticVoidMethod(const std::string &className, const std::string &methodName);
	bool callStaticVoidMethod(const std::string &className, const std::string &methodName,
		const std::string& arg1, const std::string& arg2, const std::string& arg3);
	bool callStaticVoidMethod(const std::string &className, const std::string &methodName,
		int arg1, std::string arg2, std::string arg3, std::string arg4, std::string arg5, int arg6);

	bool callStaticStringMethod(const std::string &className, const std::string &methodName,
		std::string& ret, const std::string& arg1);
	bool callStaticStringMethod(const std::string &className, const std::string &methodName,
		std::string& ret, const std::string& arg1, const std::string& arg2);

	std::string toStdString(jstring s);
	jstring toJString(const std::string &s);

	void registerNativeMethods(const std::string &className, const std::vector<NativeMethod> &methods);

private:
	friend class JavaEnvironmentFactory;

	JavaEnvironment(JavaVM* jvm, JNIEnv* env);
	jclass getJavaClass(const std::string& className);
	jmethodID getJavaStaticMethod(const std::string& className, const std::string& methodName, const std::string& methodSignature);
	jmethodID getJavaStaticMethod(jclass javaClass, const std::string& methodName, const std::string& methodSignature);

	JavaVM* m_jvm;
	JNIEnv* m_env;
};

#endif	  // JAVA_ENVIRONMENT_H
