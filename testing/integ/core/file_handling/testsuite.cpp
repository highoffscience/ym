/**
 * @file    testsuite.cpp
 * @version 1.0.0
 * @author  Forrest Jablonski
 */

#define YM_INTEG_TESTING_ACTIVE_DEFINED

#include "testsuite.h"
#include "ymglobals.h"

// Begin - Structure(s) under test
#include "fileio.h"
// End - Structure(s) under test

#include "fmt/format.h"

#include <array>
#include <cstdio>
#include <cstring>

/**
 * @brief Constructor.
 */
ym::integ::core::file_handling::TestSuite::TestSuite(void) :
   TestSuiteBase("File Handling")
{
   addTestCase<InteractiveInspection>();
   addTestCase<SmokeTest>();
   addTestCase<Class_FileIO>();
}

/**
 * @brief Interactive inspection - for debug purposes.
 *
 * @param InData -- Important values for test.
 *
 * @returns DataShuttle -- Important values acquired during test.
 */
auto ym::integ::core::file_handling::TestSuite::InteractiveInspection::run([[maybe_unused]] DataShuttle const & InData) -> DataShuttle
{
   return {};
}

/**
 * @brief Basic integrity test.
 *
 * @param InData -- Important values for test.
 *
 * @returns DataShuttle -- Important values acquired during test.
 */
auto ym::integ::core::file_handling::TestSuite::SmokeTest::run([[maybe_unused]] DataShuttle const & InData) -> DataShuttle
{
   return {};
}

/**
 * - @ref ym::common::FileIO Shall ?
 *
 * @param InData -- Important values for test.
 *
 * @returns DataShuttle -- Important values acquired during test.
 */
auto ym::integ::core::file_handling::TestSuite::Class_FileIO::run([[maybe_unused]] DataShuttle const & InData) -> DataShuttle
{
   strlit const Filename = "./core/file_handling/data.txt";
   strlit const TestData = "Go! Torchic!";

   { // write to file
      FileIO outfile(Filename, "wb");
      // TODO should check if the directory exists - or else a crash happens here if file cannot open!
      std::fputs(TestData, outfile);
   }

   auto const Exists = FileIO::exists(Filename);
   auto const NotExists = FileIO::exists("./core/file_handling/no_exists.txt");

   std::array<char, 1024uz> buffer_1{'\0'};
   { // read file
      FileIO infile(Filename);
      std::ignore = infile.fillBuffer(buffer_1);
   }

   std::array<char, buffer_1.size()> buffer_2{'\0'};
   { // read file in a different way
      FileIO infile(Filename);
      for (
         std::optional<std::span<char>> data{{buffer_2.data(), 100uz}};
         (data = infile.fillBufferPiecewise(*data));
         data = {data->data() + data->size(), data->size()})
      { // read file in one chunk at a time
      }
   }

   auto const Equaled =
      (std::strncmp(buffer_1.data(), buffer_2.data(), buffer_2.size()) == 0) &&
      (std::strncmp(buffer_1.data(), TestData, buffer_2.size()) == 0);

   return {
      {"Exists", Exists},
      {"NotExists", NotExists},
      {"BuffersEqualTestData", Equaled}
   };
}
