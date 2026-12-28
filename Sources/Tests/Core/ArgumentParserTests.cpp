#include <gtest/gtest.h>

#include <HodEngine/Core/ArgumentParser.hpp>

// The parser writes in its arguments, as in a program's argv: each one a char array of the test
namespace hod::argument_parser_tests
{
	TEST(ArgumentParser, ByItsLongNameOnly)
	{
		char  program[] = "Game.exe";
		char  projectPath[] = "--ProjectPath";
		char  projectPathValue[] = "Game.hod";
		char  validationLayers[] = "--EnableRhiValidationLayers";
		char* argv[] = {program, projectPath, projectPathValue, validationLayers};

		ArgumentParser  parser(4, argv);
		const Argument* argument = parser.GetArgument('\0', "EnableRhiValidationLayers");
		ASSERT_NE(argument, nullptr);
		EXPECT_STREQ(argument->_longName, "EnableRhiValidationLayers");
		EXPECT_EQ(argument->_valueCount, 0);

		EXPECT_EQ(parser.GetArgument('\0', "Console"), nullptr); // Not the first long argument
	}

	TEST(ArgumentParser, ByItsShortNameOnly)
	{
		char  program[] = "Game.exe";
		char  verbose[] = "--Verbose";
		char  quiet[] = "-q";
		char* argv[] = {program, verbose, quiet};

		ArgumentParser  parser(3, argv);
		const Argument* argument = parser.GetArgument('q', nullptr);
		ASSERT_NE(argument, nullptr);
		EXPECT_EQ(argument->_shortName, 'q');

		EXPECT_EQ(parser.GetArgument('x', nullptr), nullptr);
	}

	TEST(ArgumentParser, ByEitherName)
	{
		char  program[] = "HodEditor.exe";
		char  other[] = "-x";
		char  projectPath[] = "--ProjectPath";
		char  projectPathValue[] = "Game.hod";
		char* longArgv[] = {program, other, projectPath, projectPathValue};

		ArgumentParser  longParser(4, longArgv); // A short argument before: its long name, none, compared to nothing
		const Argument* longArgument = longParser.GetArgument('p', "ProjectPath");
		ASSERT_NE(longArgument, nullptr);
		ASSERT_EQ(longArgument->_valueCount, 1);
		EXPECT_STREQ(longArgument->_values[0], "Game.hod");

		char  shortName[] = "-p";
		char  shortValue[] = "Other.hod";
		char* shortArgv[] = {program, shortName, shortValue};

		ArgumentParser  shortParser(3, shortArgv);
		const Argument* shortArgument = shortParser.GetArgument('p', "ProjectPath");
		ASSERT_NE(shortArgument, nullptr);
		ASSERT_EQ(shortArgument->_valueCount, 1);
		EXPECT_STREQ(shortArgument->_values[0], "Other.hod");
	}

	TEST(ArgumentParser, NoArgument)
	{
		char  program[] = "Game.exe";
		char* argv[] = {program};

		ArgumentParser parser(1, argv);
		EXPECT_EQ(parser.GetArgument('p', "ProjectPath"), nullptr);
		EXPECT_EQ(parser.GetArgument('\0', "EnableRhiValidationLayers"), nullptr);
	}
}
