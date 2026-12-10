package com.sourcetrail;

import static org.junit.jupiter.api.Assertions.*;
import java.util.List;
import org.junit.jupiter.api.Test;
import org.apache.commons.lang3.SystemUtils;
import org.eclipse.jdt.core.JavaCore;

class UtilityTest {

	@Test
	void testGetClassPathSeparator()
	{
		if (SystemUtils.IS_OS_WINDOWS)
			assertEquals(";", Utility.getClassPathSeparator());
		else
			assertEquals(":", Utility.getClassPathSeparator());
	}

	@Test
	void testGetSupportedVersions()
	{
		List<String> allSupportedJavaVersions = List.copyOf(JavaCore.getAllJavaSourceVersionsSupportedByCompiler()).reversed();
		List<String> availableStandards = List.of(Utility.getSupportedVersions());
		
		assertLinesMatch(allSupportedJavaVersions, availableStandards);
	}
}
