package com.sourcetrail;

import java.nio.file.Path;
import org.eclipse.jdt.core.dom.ASTNode;
import org.eclipse.jdt.core.dom.BodyDeclaration;
import org.eclipse.jdt.core.dom.CompilationUnit;
import org.eclipse.jdt.core.dom.Javadoc;

public final class Utility
{
	public static Range getRange(ASTNode node, CompilationUnit compilationUnit)
	{
		int startPosition = node.getStartPosition() + 1;
		int endPosition = node.getStartPosition() + node.getLength() - 1;

		if (node instanceof BodyDeclaration && ((BodyDeclaration)node).getJavadoc() != null)
		{
			Javadoc javadoc = ((BodyDeclaration)node).getJavadoc();
			startPosition = javadoc.getStartPosition() + javadoc.getLength() + 2;
		}

		return new Range(
			compilationUnit.getLineNumber(startPosition),
			compilationUnit.getColumnNumber(startPosition),
			compilationUnit.getLineNumber(endPosition),
			compilationUnit.getColumnNumber(endPosition) + 1);
	}

	public static String getFilenameWithoutExtension(Path filePath)
	{
		return filePath.getFileName().toString().replaceFirst("[.][^.]+$", "");
	}
	
	public static String getClassPathSeparator()
	{
		return java.io.File.pathSeparator;
	}
	
	public static String[] getSupportedVersions()
	{
		// Copy this array (when it's correct) over to ToolChain.cpp - EclipseCompiler::getAvailableJavaStandards:
		// Note: Keep this function just in case it will be called/used from C++. 
		
		return new String[] {
			/* Not yet supported:
			"28",
			*/

			"27",
			"26",
			"25",
			"24",
			"23",
			"22",
			"21",
			"20",
			"19",
			"18",
			"17",
			"16",
			"15",
			"14",
			"13",
			"12",
			"11",
			"10",
			"9",
			"1.8"

			/* Unsupported:
			"1.7",
			"1.6",
			"1.5",
			"1.4",
			"1.3",
			"1.2",
			"1.1"
			*/
		};
	}
}
