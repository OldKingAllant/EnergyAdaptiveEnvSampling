// FormatTests.cpp : Defines the entry point for the application.
//

#include "FormatTests.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_assertion_result.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Test normal string") {
	char writebuf[256] = {};
	auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "TEST");
	REQUIRE(written == sizeof("TEST") - 1);
	REQUIRE(std::string{ writebuf } == "TEST");
}

TEST_CASE("Test escaped chars") {
	SECTION("Test slash") {
		char writebuf[256] = {};
		char src[256] = {};
		src[0] = '\\';
		src[1] = '\\';
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 1);
		REQUIRE(std::string{ writebuf } == "\\");
	}

	SECTION("Test multiple") {
		char writebuf[256] = {};
		char src[256] = {};
		src[0] = '\\';
		src[1] = '\\';
		src[2] = '\\';
		src[3] = 'a';
		src[4] = '\\';
		src[5] = 'b';
		src[6] = '\\';
		src[7] = 'f';
		src[8] = '\\';
		src[9] = 'n';
		src[10] = '\\';
		src[11] = 'r';
		src[12] = '\\';
		src[13] = 't';
		src[14] = '\\';
		src[15] = 'v';
		src[16] = '\\';
		src[17] = '\'';
		src[18] = '\\';
		src[19] = '\"';
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 10);
		REQUIRE(std::string{ writebuf } == "\\\a\b\f\n\r\t\v\'\"");
	}

	SECTION("Escaped hex ascii") {
		char writebuf[256] = {};
		char src[256] = {};

		src[0] = '\\';
		src[1] = 'x';
		src[2] = '4';
		src[3] = '1';

		src[4] = '\\';
		src[5] = 'x';
		src[6] = '5';
		src[7] = '0';

		src[8] = '\\';
		src[9] = 'x';
		src[10] = '5';
		src[11] = '0';

		src[12] = '\\';
		src[13] = 'x';
		src[14] = '4';
		src[15] = 'C';

		src[16] = '\\';
		src[17] = 'x';
		src[18] = '4';
		src[19] = '5';

		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 5);
		REQUIRE(std::string{ writebuf } == "APPLE");
	}

	SECTION("Test wrong escape") {
		char writebuf[256] = {};
		char src[256] = {};
		src[0] = '\\';
		src[1] = 'c';
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 1);
		REQUIRE(std::string{ writebuf } == "c");
	}

	SECTION("Test incomplete escape") {
		char writebuf[256] = {};
		char src[256] = {};
		src[0] = '\\';
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 0);
		//REQUIRE(std::string{ writebuf } == "c");
	}

	SECTION("Test incomplete hex escape") {
		char writebuf[256] = {};
		char src[256] = {};
		src[0] = '\\';
		src[1] = 'x';
		src[2] = '8';
		src[3] = 'N';
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 2);
		REQUIRE(std::string{ writebuf } == "\bN");
	}
}

TEST_CASE("Test escaped %") {
	char writebuf[256] = {};
	char src[256] = {};
	src[0] = '%';
	src[1] = '%';
	auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
	REQUIRE(written == 1);
	REQUIRE(std::string{ writebuf } == "%");
}

TEST_CASE("Test missing format") {
	SECTION("Missing at begin") {
		char writebuf[256] = {};
		char src[256] = "% NOT DISPLAYED";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == 0);
		//REQUIRE(std::string{ writebuf } == "%");
	}

	SECTION("Missing at end") {
		char writebuf[256] = {};
		char src[256] = "DISPLAYED%";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == sizeof("DISPLAYED") - 1);
		REQUIRE(std::string{ writebuf } == "DISPLAYED");
	}

	SECTION("Missing in middle") {
		char writebuf[256] = {};
		char src[256] = "DISPLAYED%NOT DISPLAYED";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), src);
		REQUIRE(written == sizeof("DISPLAYED") - 1);
		REQUIRE(std::string{ writebuf } == "DISPLAYED");
	}
}

////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST DECIMAL //////////////////////////////////

TEST_CASE("Test signed decimal") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %d is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}
	
	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %d is", -256);
		REQUIRE(std::string{ writebuf } == "The number: -256 is");
	}

	SECTION("Number is positive with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+d is", 256);
		REQUIRE(std::string{ writebuf } == "The number: +256 is");
	}

	SECTION("Number is negative with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+d is", -256);
		REQUIRE(std::string{ writebuf } == "The number: -256 is");
	}
}

TEST_CASE("Test signed long decimal") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ld is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ld is", -256);
		REQUIRE(std::string{ writebuf } == "The number: -256 is");
	}

	SECTION("Number is positive with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+ld is", 256);
		REQUIRE(std::string{ writebuf } == "The number: +256 is");
	}

	SECTION("Number is negative with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+ld is", -256);
		REQUIRE(std::string{ writebuf } == "The number: -256 is");
	}

	SECTION("Format does not have d specifier") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %l is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}
}

TEST_CASE("Test signed long long decimal") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %lld is", (int64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %lld is", (int64_t)-256);
		REQUIRE(std::string{ writebuf } == "The number: -256 is");
	}

	SECTION("Number is positive with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+lld is", (int64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: +256 is");
	}

	SECTION("Number is negative with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+lld is", (int64_t)-256);
		REQUIRE(std::string{ writebuf } == "The number: -256 is");
	}

	SECTION("Format does not have d specifier") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ll is", (int64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}

	SECTION("Number is INT64_MAX") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %lld is", (int64_t)INT64_MAX);
		REQUIRE(std::string{ writebuf } == "The number: 9223372036854775807 is");
	}
}

TEST_CASE("Test unsigned decimal") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ud is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ud is", -256);
		REQUIRE(std::string{ writebuf } == "The number: 4294967040 is");
	}

	SECTION("Number is positive with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+ud is", 256);
		REQUIRE(std::string{ writebuf } == "The number: +256 is");
	}

	SECTION("Number is negative with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+ud is", -256);
		REQUIRE(std::string{ writebuf } == "The number: +4294967040 is");
	}

	SECTION("Format does not have d specifier") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %u is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}
}

TEST_CASE("Test unsigned long long decimal") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ulld is", (uint64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}

	SECTION("Number is positive with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+ulld is", (uint64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: +256 is");
	}

	SECTION("Format does not have d specifier") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ull is", (uint64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: 256 is");
	}

	SECTION("Number is INT64_MAX") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ulld is", (uint64_t)INT64_MAX);
		REQUIRE(std::string{ writebuf } == "The number: 9223372036854775807 is");
	}

	SECTION("Number is -1") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ulld is", (uint64_t)-1);
		REQUIRE(std::string{ writebuf } == "The number: 18446744073709551615 is");
	}
}

////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST HEX //////////////////////////////////////

TEST_CASE("Test signed hex") {
	SECTION("Number is positive lowercase") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %x is", 0xAA);
		REQUIRE(std::string{ writebuf } == "The number: aa is");
	}

	SECTION("Number is positive uppercase") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %X is", 0xAA);
		REQUIRE(std::string{ writebuf } == "The number: AA is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %x is", -256);
		REQUIRE(std::string{ writebuf } == "The number: ffffff00 is");
	}

	// Plus is ignored

	SECTION("Number is positive with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+x is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 100 is");
	}

	SECTION("Number is negative with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %+x is", -256);
		REQUIRE(std::string{ writebuf } == "The number: ffffff00 is");
	}
}

// Should have no difference with signed version

TEST_CASE("Test unsigned hex") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ux is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 100 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ux is", -256);
		REQUIRE(std::string{ writebuf } == "The number: ffffff00 is");
	}
}

TEST_CASE("Test unsigned long long hex") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ullx is", (int64_t)256);
		REQUIRE(std::string{ writebuf } == "The number: 100 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %ullx is", (int64_t)-256);
		REQUIRE(std::string{ writebuf } == "The number: ffffffffffffff00 is");
	}
}

////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST BIN //////////////////////////////////////

TEST_CASE("Test signed bin") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %b is", 5);
		REQUIRE(std::string{ writebuf } == "The number: 101 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %b is", -1);
		REQUIRE(std::string{ writebuf } == "The number: 11111111111111111111111111111111 is");
	}
}

////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST OCT //////////////////////////////////////

TEST_CASE("Test signed oct") {
	SECTION("Number is positive") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %o is", 256);
		REQUIRE(std::string{ writebuf } == "The number: 400 is");
	}

	SECTION("Number is negative") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %o is", -1);
		REQUIRE(std::string{ writebuf } == "The number: 37777777777 is");
	}
}

////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST C/S //////////////////////////////////////

TEST_CASE("Test char") {
	SECTION("Char") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The char: %c is", (uint32_t)'A');
		REQUIRE(std::string{ writebuf } == "The char: A is");
	}
}

TEST_CASE("Test string") {
	SECTION("String") {
		char writebuf[256] = {};
		const char* S = "MYSTRING";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The char: %s is", S);
		REQUIRE(std::string{ writebuf } == "The char: MYSTRING is");
	}
}

////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST BASE /////////////////////////////////////

TEST_CASE("Test base") {
	// No effect on char, string and decimals
	SECTION("Char") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The char: %#c is", (uint32_t)'A');
		REQUIRE(std::string{ writebuf } == "The char: A is");
	}

	SECTION("String") {
		char writebuf[256] = {};
		const char* S = "MYSTRING";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The char: %#s is", S);
		REQUIRE(std::string{ writebuf } == "The char: MYSTRING is");
	}

	SECTION("Decimal") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %#d is", 255);
		REQUIRE(std::string{ writebuf } == "The number: 255 is");
	}

	SECTION("Long Long Unsigned Decimal") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %#ulld is", (uint64_t)255);
		REQUIRE(std::string{ writebuf } == "The number: 255 is");
	}

	// Effect on other bases

	SECTION("Hex") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %#X is", 255);
		REQUIRE(std::string{ writebuf } == "The number: 0xFF is");
	}

	SECTION("Bin") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %#b is", 255);
		REQUIRE(std::string{ writebuf } == "The number: 0b11111111 is");
	}

	SECTION("Oct") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "The number: %#o is", 255);
		REQUIRE(std::string{ writebuf } == "The number: O377 is");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST PADDING /////////////////////////////////////

TEST_CASE("Test padding string") {
	SECTION("Right padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10s]", S);
		REQUIRE(std::string{ writebuf } == "[     Hello]");
	}

	SECTION("Right padding with plus") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%+10s]", S);
		REQUIRE(std::string{ writebuf } == "[     Hello]");
	}

	SECTION("Left padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%-10s]", S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}
}

TEST_CASE("Padding number") {
	SECTION("Decimal") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10d]", 255);
		REQUIRE(std::string{ writebuf } == "[       255]");
	}

	SECTION("Long Long Unsigned Decimal") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10ulld]", (uint64_t)255);
		REQUIRE(std::string{ writebuf } == "[       255]");
	}

	SECTION("Hex") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10X]", 255);
		REQUIRE(std::string{ writebuf } == "[        FF]");
	}

	SECTION("Bin") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10b]", 255);
		REQUIRE(std::string{ writebuf } == "[  11111111]");
	}

	SECTION("Oct") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10o]", 255);
		REQUIRE(std::string{ writebuf } == "[       377]");
	}

	SECTION("Works with shown base hex") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#10X]", 255);
		REQUIRE(std::string{ writebuf } == "[      0xFF]");
	}

	SECTION("Works with shown base bin") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#10b]", 5);
		REQUIRE(std::string{ writebuf } == "[     0b101]");
	}

	SECTION("Works with shown base oct") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#10o]", 255);
		REQUIRE(std::string{ writebuf } == "[      O377]");
	}

	SECTION("Works with shown base hex on the left") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#-10X]", 255);
		REQUIRE(std::string{ writebuf } == "[0xFF      ]");
	}

	SECTION("Works with plus") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10+d]", 255);
		REQUIRE(std::string{ writebuf } == "[      +255]");
	}

	SECTION("Works with plus on the left") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%-10+d]", 255);
		REQUIRE(std::string{ writebuf } == "[+255      ]");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST TRUNCATE ////////////////////////////////////

TEST_CASE("Test truncate string") {
	SECTION("More") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%.10s]", S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("Less") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%.4s]", S);
		REQUIRE(std::string{ writebuf } == "[Hell]");
	}
}

TEST_CASE("Test truncate number") {
	SECTION("More") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#.8X]", 0xFF);
		REQUIRE(std::string{ writebuf } == "[0x000000FF]");
	}

	SECTION("Less") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#.1x]", 0x1F);
		REQUIRE(std::string{ writebuf } == "[0x1]");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST VAR PAD/TRUNC ///////////////////////////////

TEST_CASE("Test variable truncate string") {
	SECTION("More") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%.*s]", 10, S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("Less") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%.*s]", 4, S);
		REQUIRE(std::string{ writebuf } == "[Hell]");
	}
}

TEST_CASE("Test variable padding string") {
	SECTION("Right") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*s]", 10, S);
		REQUIRE(std::string{ writebuf } == "[     Hello]");
	}

	SECTION("Left") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*s]", -10, S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST PAD + TRUNC /////////////////////////////////

TEST_CASE("Test constant pad+trunc") {
	SECTION("Equal") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10.10s]", S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("More padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%12.10s]", S);
		REQUIRE(std::string{ writebuf } == "[  Hello     ]");
	}

	SECTION("Less padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%8.10s]", S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("More truncate") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10.12s]", S);
		REQUIRE(std::string{ writebuf } == "[Hello       ]");
	}

	SECTION("Less truncate") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10.8s]", S);
		REQUIRE(std::string{ writebuf } == "[  Hello   ]");
	}

	SECTION("Truncate smaller than string") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10.4s]", S);
		REQUIRE(std::string{ writebuf } == "[      Hell]");
	}

	SECTION("Negative padding works") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%-10.4s]", S);
		REQUIRE(std::string{ writebuf } == "[Hell      ]");
	}

	SECTION("Negative padding but absolute is less than truncate") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%-10.11s]", S);
		REQUIRE(std::string{ writebuf } == "[Hello      ]");
	}

	SECTION("Truncate hex to 8 + bigger padding to the right") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#12.8X]", 0xFF);
		REQUIRE(std::string{ writebuf } == "[  0x000000FF]");
	}

	SECTION("Truncate hex to 8 + bigger padding to the left") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%#-12.8X]", 0xFF);
		REQUIRE(std::string{ writebuf } == "[0x000000FF  ]");
	}
}

TEST_CASE("Test variable pad+trunc") {
	SECTION("Equal") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*.*s]", 10, 10, S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("More padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*.*s]", 12, 10, S);
		REQUIRE(std::string{ writebuf } == "[  Hello     ]");
	}

	SECTION("Negative padding works") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*.*s]", -10, 4, S);
		REQUIRE(std::string{ writebuf } == "[Hell      ]");
	}
}

TEST_CASE("Test variable pad + constant trunc") {
	SECTION("Equal") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*.10s]", 10, S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("More padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*.10s]", 12, S);
		REQUIRE(std::string{ writebuf } == "[  Hello     ]");
	}

	SECTION("Negative padding works") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%*.4s]", -10, S);
		REQUIRE(std::string{ writebuf } == "[Hell      ]");
	}
}

TEST_CASE("Test constant pad + variable trunc") {
	SECTION("Equal") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%10.*s]", 10, S);
		REQUIRE(std::string{ writebuf } == "[Hello     ]");
	}

	SECTION("More padding") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%12.*s]", 10, S);
		REQUIRE(std::string{ writebuf } == "[  Hello     ]");
	}

	SECTION("Negative padding works") {
		char writebuf[256] = {};
		const char* S = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%-10.*s]", 4, S);
		REQUIRE(std::string{ writebuf } == "[Hell      ]");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////  TEST MULTIPLE ////////////////////////////////////

TEST_CASE("Test same") {
	SECTION("Two") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%d %d", 1, 12);
		REQUIRE(std::string{ writebuf } == "1 12");
	}

	SECTION("Three") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%d %d %d", 1, 12, 20);
		REQUIRE(std::string{ writebuf } == "1 12 20");
	}

	SECTION("Four") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%d %d %d %d", 1, 12, 20, 31);
		REQUIRE(std::string{ writebuf } == "1 12 20 31");
	}

	SECTION("Five") {
		char writebuf[256] = {};
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%d %d %d %d %d", 1, 12, 20, 31, 35);
		REQUIRE(std::string{ writebuf } == "1 12 20 31 35");
	}
}

TEST_CASE("Test multiple types") {
	SECTION("Two") {
		char writebuf[256] = {};
		const char S[] = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%s : %c", S, 'C');
		REQUIRE(std::string{ writebuf } == "Hello : C");
	}

	SECTION("Three") {
		char writebuf[256] = {};
		const char S[] = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%s : %c : %d", S, 'C', 10);
		REQUIRE(std::string{ writebuf } == "Hello : C : 10");
	}

	SECTION("Four") {
		char writebuf[256] = {};
		const char S[] = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%s : %c : %d : %x", S, 'C', 10, 0xab);
		REQUIRE(std::string{ writebuf } == "Hello : C : 10 : ab");
	}

	SECTION("Five") {
		char writebuf[256] = {};
		const char S[] = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%s : %c : %d : %x : %X", S, 'C', 10, 0xab, 0xAB);
		REQUIRE(std::string{ writebuf } == "Hello : C : 10 : ab : AB");
	}

	SECTION("Six") {
		char writebuf[256] = {};
		const char S[] = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "%s : %c : %d : %x : %X : %b", S, 'C', 10, 0xab, 0xAB, 0b101);
		REQUIRE(std::string{ writebuf } == "Hello : C : 10 : ab : AB : 101");
	}
}

TEST_CASE("Complex tests cases") {
	SECTION("Aligned string + truncated number") {
		char writebuf[256] = {};
		const char S[] = "Hello";
		auto written = FORMAT_SnPrintf(writebuf, sizeof(writebuf), "[%-10s%#10.*X]", S, 4, 0xAA);
		REQUIRE(std::string{ writebuf } == "[Hello         0x00AA]");
	}
}