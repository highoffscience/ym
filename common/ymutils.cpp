/**
 * @file    ymutils.cpp
 * @version 1.0.0
 * @author  Forrest Jablonski
 */

#include "ymutils.h"

#include "fmt/format.h"

#if (YM_CPP_STANDARD >= 23) && (YM_LITE == 0)

   /** formatter
    *
    * @brief Helper class to format std::stacktrace types for use in the fmt library.
    */
   auto fmt::formatter<std::stacktrace>::format(std::stacktrace s, fmt::format_context & ctx_ref) const -> fmt::format_context::iterator
   {
      return fmt::formatter<fmt::string_view>::format(std::to_string(s), ctx_ref);
   }

#endif
