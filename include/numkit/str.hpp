/// @file str.hpp
/// @defgroup group_str String Manipulation, Formatting, Base Conversion, and Regular Expressions
/// @brief Pure L1 text predicates, joining/splitting, editing, numeric formatting, radix conversions, and `keel::regex`-backed regular expressions.
#pragma once

#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/value.hpp>
#include <numkit/value/value_out.hpp>

#ifndef NUMKIT_STR_API
#  if defined(_WIN32) || defined(__CYGWIN__)
#    if defined(NUMKIT_STR_EXPORTS)
#      define NUMKIT_STR_API __declspec(dllexport)
#    elif defined(NUMKIT_STR_STATIC)
#      define NUMKIT_STR_API
#    else
#      define NUMKIT_STR_API __declspec(dllimport)
#    endif
#  else
#    if defined(__GNUC__) && __GNUC__ >= 4
#      define NUMKIT_STR_API __attribute__((visibility("default")))
#    else
#      define NUMKIT_STR_API
#    endif
#  endif
#endif

namespace numkit {
class PluginContext;
} // namespace numkit

namespace numkit::str {

/// @addtogroup group_str
/// @{

/// @brief Register all string, formatting, base-conversion, and regex builtins into \p ctx.
/// @param ctx  Target plugin context receiving the string entries.
NUMKIT_STR_API void install(PluginContext &ctx);

// ── Comparisons & Predicates ──────────────────────────────────────────────────

/// @brief Compare text values element-wise with case sensitivity (`strcmp(s1, s2)`).
/// @param s1  First text scalar, string array, or cell array of char vectors.
/// @param s2  Second text scalar, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar or logical array of match results.
[[nodiscard]] NUMKIT_STR_API Value strcmp(const Value &s1, const Value &s2, keel::Allocator *mr = nullptr);

/// @brief Compare text values element-wise ignoring ASCII case (`strcmpi(s1, s2)`).
/// @param s1  First text scalar, string array, or cell array of char vectors.
/// @param s2  Second text scalar, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar or logical array of match results.
[[nodiscard]] NUMKIT_STR_API Value strcmpi(const Value &s1, const Value &s2, keel::Allocator *mr = nullptr);

/// @brief Compare up to \p n leading characters of text values (`strncmp(s1, s2, n)`).
/// @param s1  First text scalar, string array, or cell array of char vectors.
/// @param s2  Second text scalar, string array, or cell array of char vectors.
/// @param n   Maximum leading character count to compare.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar or logical array of match results.
[[nodiscard]] NUMKIT_STR_API Value strncmp(const Value &s1, const Value &s2, keel::usize n, keel::Allocator *mr = nullptr);

/// @overload
/// @param s1  First text scalar, string array, or cell array of char vectors.
/// @param s2  Second text scalar, string array, or cell array of char vectors.
/// @param n   Numeric scalar specifying leading character count to compare.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar or logical array of match results.
[[nodiscard]] NUMKIT_STR_API Value strncmp(const Value &s1, const Value &s2, const Value &n, keel::Allocator *mr = nullptr);

/// @brief Compare up to \p n leading characters ignoring ASCII case (`strncmpi(s1, s2, n)`).
/// @param s1  First text scalar, string array, or cell array of char vectors.
/// @param s2  Second text scalar, string array, or cell array of char vectors.
/// @param n   Maximum leading character count to compare.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar or logical array of match results.
[[nodiscard]] NUMKIT_STR_API Value strncmpi(const Value &s1, const Value &s2, keel::usize n, keel::Allocator *mr = nullptr);

/// @overload
/// @param s1  First text scalar, string array, or cell array of char vectors.
/// @param s2  Second text scalar, string array, or cell array of char vectors.
/// @param n   Numeric scalar specifying leading character count to compare.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar or logical array of match results.
[[nodiscard]] NUMKIT_STR_API Value strncmpi(const Value &s1, const Value &s2, const Value &n, keel::Allocator *mr = nullptr);

/// @brief Find indices of rows or elements matching prefix or exact text (`strmatch(pat, arr[, 'exact'])`).
/// @param pat   Prefix or exact text pattern to search for.
/// @param arr   Char matrix, cell array of char vectors, or string array.
/// @param mode  Optional `'exact'` flag for exact equality matching.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Column vector of 1-based matching indices.
[[nodiscard]] NUMKIT_STR_API Value strmatch(const Value &pat, const Value &arr, const Value &mode = Value(), keel::Allocator *mr = nullptr);

/// @brief Test whether text elements exactly match any pattern (`matches(str, pat)`).
/// @param str  Text input (char, string array, or cellstr).
/// @param pat  Pattern or array of alternative patterns.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value matches(const Value &str, const Value &pat, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Text input (char, string array, or cellstr).
/// @param pat   Pattern or array of alternative patterns.
/// @param opts  Optional Name-Value options (`'IgnoreCase'`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value matches(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Test whether text contains any pattern (`contains(str, pat)`).
/// @param str  Text input (char, string array, or cellstr).
/// @param pat  Substring pattern or array of alternative patterns.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value contains(const Value &str, const Value &pat, keel::Allocator *mr = nullptr);

/// @overload
/// @param str         Text input (char, string array, or cellstr).
/// @param pat         Substring pattern or array of alternative patterns.
/// @param ignoreCase  Whether ASCII case is ignored during matching.
/// @param mr          Memory resource for output allocation (`nullptr` for process default).
/// @return            Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value contains(const Value &str, const Value &pat, bool ignoreCase, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Text input (char, string array, or cellstr).
/// @param pat   Substring pattern or array of alternative patterns.
/// @param opts  Optional Name-Value options (`'IgnoreCase'`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value contains(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Test whether text starts with any prefix pattern (`startsWith(str, pat)`).
/// @param str  Text input (char, string array, or cellstr).
/// @param pat  Prefix pattern or array of alternative prefixes.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value startsWith(const Value &str, const Value &pat, keel::Allocator *mr = nullptr);

/// @overload
/// @param str         Text input (char, string array, or cellstr).
/// @param pat         Prefix pattern or array of alternative prefixes.
/// @param ignoreCase  Whether ASCII case is ignored during matching.
/// @param mr          Memory resource for output allocation (`nullptr` for process default).
/// @return            Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value startsWith(const Value &str, const Value &pat, bool ignoreCase, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Text input (char, string array, or cellstr).
/// @param pat   Prefix pattern or array of alternative prefixes.
/// @param opts  Optional Name-Value options (`'IgnoreCase'`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value startsWith(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Test whether text ends with any suffix pattern (`endsWith(str, pat)`).
/// @param str  Text input (char, string array, or cellstr).
/// @param pat  Suffix pattern or array of alternative suffixes.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value endsWith(const Value &str, const Value &pat, keel::Allocator *mr = nullptr);

/// @overload
/// @param str         Text input (char, string array, or cellstr).
/// @param pat         Suffix pattern or array of alternative suffixes.
/// @param ignoreCase  Whether ASCII case is ignored during matching.
/// @param mr          Memory resource for output allocation (`nullptr` for process default).
/// @return            Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value endsWith(const Value &str, const Value &pat, bool ignoreCase, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Text input (char, string array, or cellstr).
/// @param pat   Suffix pattern or array of alternative suffixes.
/// @param opts  Optional Name-Value options (`'IgnoreCase'`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Logical scalar or array matching \p str shape.
[[nodiscard]] NUMKIT_STR_API Value endsWith(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Test which characters are ASCII letters (`isletter(s)`).
/// @param s   Char array or scalar string.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical array marking alphabetic characters.
[[nodiscard]] NUMKIT_STR_API Value isletter(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Test which characters are ASCII whitespace (`isspace(s)`).
/// @param s   Char array or scalar string.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical array marking whitespace characters.
[[nodiscard]] NUMKIT_STR_API Value isspace(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Test whether characters belong to a character class (`isstrprop(s, category)`).
/// @param s         Char array or scalar string.
/// @param category  Class name (`'alpha'`, `'digit'`, `'alphanum'`, `'lower'`, `'upper'`, `'punct'`, `'space'`, `'wspace'`, `'xdigit'`, `'cntrl'`, `'graphic'`, `'print'`).
/// @param mr        Memory resource for output allocation (`nullptr` for process default).
/// @return          Logical array marking matching characters.
[[nodiscard]] NUMKIT_STR_API Value isstrprop(const Value &s, keel::StringRef category, keel::Allocator *mr = nullptr);

/// @overload
/// @param s         Char array or scalar string.
/// @param category  Text scalar naming the character category.
/// @param mr        Memory resource for output allocation (`nullptr` for process default).
/// @return          Logical array marking matching characters.
[[nodiscard]] NUMKIT_STR_API Value isstrprop(const Value &s, const Value &category, keel::Allocator *mr = nullptr);

/// @overload
/// @param s         Character/string input or cell array of strings.
/// @param category  Text scalar naming the character category.
/// @param opts      Name-Value options (e.g., `'ForceCellOutput'`).
/// @param mr        Memory resource for output allocation (`nullptr` for process default).
/// @return          Logical array or cell array of logical arrays.
[[nodiscard]] NUMKIT_STR_API Value isstrprop(const Value &s, const Value &category, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Test whether \p s is a 1x1 string scalar (`isstringscalar(s)` / `isStringScalar(s)`).
/// @param s   Input Value to inspect.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar `true` iff \p s is a scalar `STRING` Value.
[[nodiscard]] NUMKIT_STR_API Value isstringscalar(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Alias for @ref isstringscalar matching PascalCase spelling (`isStringScalar(s)`).
/// @param s   Input Value to inspect.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Logical scalar `true` iff \p s is a scalar `STRING` Value.
[[nodiscard]] inline Value isStringScalar(const Value &s, keel::Allocator *mr = nullptr) {
    return isstringscalar(s, mr);
}

/// @brief Validate and resolve an abbreviated text choice (`validatestring(str, validStrings)`).
/// @param str           Candidate text scalar.
/// @param validStrings  Cell array, string array, or char vector of allowed values.
/// @param mr            Memory resource for output allocation (`nullptr` for process default).
/// @return              Matched canonical char vector.
[[nodiscard]] NUMKIT_STR_API Value validatestring(const Value &str, const Value &validStrings, keel::Allocator *mr = nullptr);

/// @overload
/// @param str           Candidate text scalar.
/// @param validStrings  Cell array, string array, or char vector of allowed values.
/// @param opts          Optional diagnostic function/variable/argument metadata.
/// @param mr            Memory resource for output allocation (`nullptr` for process default).
/// @return              Matched canonical char vector.
[[nodiscard]] NUMKIT_STR_API Value validatestring(const Value &str, const Value &validStrings, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

// ── Joining, Splitting & Construction ─────────────────────────────────────────

/// @brief Concatenate text inputs horizontally with cell/string broadcasting (`strcat(s1, ...)`).
/// @param parts  Input text arguments or cell/string arrays.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Concatenated char vector, string array, or cell array.
[[nodiscard]] NUMKIT_STR_API Value strcat(keel::ArrayRef<Value> parts, keel::Allocator *mr = nullptr);

/// @brief Literally concatenate text inputs without trimming (`append(s1, ...)`).
/// @param parts  Input text arguments.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Concatenated char vector.
[[nodiscard]] NUMKIT_STR_API Value append(keel::ArrayRef<Value> parts, keel::Allocator *mr = nullptr);

/// @brief Join cell array elements with a scalar or interleaved delimiter (`strjoin(c[, delim])`).
/// @param c      Cell array of text elements.
/// @param delim  Delimiter string inserted between consecutive elements.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Joined char vector.
[[nodiscard]] NUMKIT_STR_API Value strjoin(const Value &c, keel::StringRef delim, keel::Allocator *mr = nullptr);

/// @overload
/// @param c      Cell array of text elements.
/// @param delim  Optional delimiter scalar or cell array of `numel(c)-1` delimiters (default `' '`).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Joined char vector.
[[nodiscard]] NUMKIT_STR_API Value strjoin(const Value &c, const Value &delim = Value(), keel::Allocator *mr = nullptr);

/// @brief Join elements of a string or cell array along columns (`join(arr[, delim])`).
/// @param arr    String array or cell array of text.
/// @param delim  Optional delimiter scalar (default `' '`).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Joined string scalar or string column array.
[[nodiscard]] NUMKIT_STR_API Value join(const Value &arr, const Value &delim = Value::Empty, keel::Allocator *mr = nullptr);

/// @overload
/// @param arr    String array or cell array of text.
/// @param delim  Delimiter scalar.
/// @param dim    Dimension index (reserved for compatibility).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Joined string scalar or string column array.
[[nodiscard]] NUMKIT_STR_API Value join(const Value &arr, const Value &delim, const Value &dim, keel::Allocator *mr = nullptr);

/// @brief Split text at delimiters (`[c, matches] = strsplit(s[, delim[, Name, Value]])`).
/// @param s     Input text scalar to split.
/// @param opts  Optional delimiter and `'CollapseDelimiters'` Name-Value pair.
/// @param outs  Output slice (`[c]` or `[c, matches]`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void strsplit(const Value &s, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @overload
/// @param s     Input text scalar to split.
/// @param opts  Optional delimiter and `'CollapseDelimiters'` Name-Value pair.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Cell row vector of split substrings.
[[nodiscard]] inline Value strsplit(const Value &s, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value out; strsplit(s, opts, keel::MutArrayRef<Value>(&out, 1u), mr); return out;
}

/// @brief Typed multi-output @ref strsplit returning `[c]` or `[c, matches]`.
/// @tparam N    Output arity in `[1, 2]`.
/// @param s     Input text scalar to split.
/// @param opts  Optional delimiter and `'CollapseDelimiters'` Name-Value pair.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple `{c[, matches]}`.
template <keel::usize N> requires (N >= 1u && N <= 2u)
[[nodiscard]] inline ValueOut<N> strsplit(const Value &s, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; strsplit(s, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @overload
/// @param s      Input text scalar to split.
/// @param delim  Delimiter string.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Cell row vector of split substrings.
[[nodiscard]] NUMKIT_STR_API Value strsplit(const Value &s, keel::StringRef delim, keel::Allocator *mr = nullptr);

/// @overload
/// @param s      Input text scalar to split.
/// @param delim  Delimiter scalar or cell array of delimiters.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Cell row vector of split substrings.
[[nodiscard]] NUMKIT_STR_API Value strsplit(const Value &s, const Value &delim, keel::Allocator *mr = nullptr);

/// @brief Split text keeping empty fields (`split(s[, delim])`).
/// @param s      Input char or string scalar.
/// @param delim  Optional delimiter text (default `' '`).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Column string array or cell array matching \p s class.
[[nodiscard]] NUMKIT_STR_API Value split(const Value &s, const Value &delim = Value::Empty, keel::Allocator *mr = nullptr);

/// @overload
/// @param s      Input char or string scalar.
/// @param delim  Delimiter text.
/// @param dim    Dimension argument (reserved for compatibility).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Column string array or cell array matching \p s class.
[[nodiscard]] NUMKIT_STR_API Value split(const Value &s, const Value &delim, const Value &dim, keel::Allocator *mr = nullptr);

/// @brief Split text at LF, CR, or CRLF line breaks (`splitlines(s)`).
/// @param s   Input text scalar.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Column cell array of line char vectors.
[[nodiscard]] NUMKIT_STR_API Value splitlines(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Extract first delimiter-separated token and remainder (`[tok, rem] = strtok(str[, delim])`).
/// @param str    Input text scalar.
/// @param delim  Optional delimiter character set (default ASCII whitespace).
/// @param outs   Output slice (`[tok]` or `[tok, rem]`).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void strtok(const Value &str, const Value &delim, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @overload
/// @param str    Input text scalar.
/// @param delim  Optional delimiter character set (default ASCII whitespace).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       First token char vector.
[[nodiscard]] inline Value strtok(const Value &str, const Value &delim = Value(), keel::Allocator *mr = nullptr) {
    Value out; strtok(str, delim, keel::MutArrayRef<Value>(&out, 1u), mr); return out;
}

/// @brief Typed multi-output @ref strtok returning `[tok]` or `[tok, rem]`.
/// @tparam N     Output arity in `[1, 2]`.
/// @param str    Input text scalar.
/// @param delim  Optional delimiter character set (default ASCII whitespace).
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Structured tuple `{tok[, rem]}`.
template <keel::usize N> requires (N >= 1u && N <= 2u)
[[nodiscard]] inline ValueOut<N> strtok(const Value &str, const Value &delim = Value(), keel::Allocator *mr = nullptr) {
    Value buf[N]; strtok(str, delim, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @brief Construct a row char vector of \p n space characters (`blanks(n)`).
/// @param n   Number of spaces.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    1x\p n char vector of spaces.
[[nodiscard]] NUMKIT_STR_API Value blanks(keel::usize n, keel::Allocator *mr = nullptr);

/// @overload
/// @param n   Numeric scalar specifying number of spaces.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    1xN char vector of spaces.
[[nodiscard]] NUMKIT_STR_API Value blanks(const Value &n, keel::Allocator *mr = nullptr);

/// @brief Return a newline character (`'\n'`).
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    1x1 char array containing `'\n'`.
[[nodiscard]] NUMKIT_STR_API Value newline(keel::Allocator *mr = nullptr);

/// @brief Construct an empty string array from explicit dimensions (`strings(dims...)`).
/// @param dims  Target dimensions slice.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      String scalar or string array filled with `""`.
[[nodiscard]] NUMKIT_STR_API Value stringsND(keel::ArrayRef<keel::usize> dims, keel::Allocator *mr = nullptr);

/// @brief Construct an empty string array from Value size arguments (`strings(sz1, ...)`).
/// @param dimsArgs  Scalar or vector size arguments.
/// @param mr        Memory resource for output allocation (`nullptr` for process default).
/// @return          String scalar or string array filled with `""`.
[[nodiscard]] NUMKIT_STR_API Value strings(keel::ArrayRef<Value> dimsArgs, keel::Allocator *mr = nullptr);

// ── Editing, Searching & Extraction ───────────────────────────────────────────

/// @brief Convert ASCII letters in text to uppercase (`upper(s)`).
/// @param s   Char array, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Uppercased text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value upper(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Convert ASCII letters in text to lowercase (`lower(s)`).
/// @param s   Char array, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Lowercased text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value lower(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Strip leading and trailing whitespace (`strtrim(s)`).
/// @param s   Char array, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Trimmed text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value strtrim(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Strip trailing whitespace and null bytes (`deblank(s)`).
/// @param s   Char array, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Deblanked text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value deblank(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Strip leading and/or trailing whitespace (`strip(s)`).
/// @param s   Char array, string array, or cell array of char vectors.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Stripped text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value strip(const Value &s, keel::Allocator *mr = nullptr);

/// @overload
/// @param s     Char array, string array, or cell array of char vectors.
/// @param side  Side selector (`'left'`, `'right'`, or `'both'`).
/// @param ch    Optional strip character set.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Stripped text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value strip(const Value &s, const Value &side, const Value &ch = Value(), keel::Allocator *mr = nullptr);

/// @brief Pad text elements to width \p n (`pad(s, n[, side[, padChar]])`).
/// @param s        Char array, string array, or cell array of char vectors.
/// @param n        Target minimum character width.
/// @param side     Optional side (`'left'`, `'right'`, `'both'`).
/// @param padChar  Optional single padding character (default `' '`).
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Padded text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value pad(const Value &s, keel::usize n, const Value &side = Value(), const Value &padChar = Value(), keel::Allocator *mr = nullptr);

/// @overload
/// @param s     Char array, string array, or cell array of char vectors.
/// @param opt1  Optional target width or side selector.
/// @param opt2  Optional side selector or padding character.
/// @param opt3  Optional padding character.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Padded text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value pad(const Value &s, const Value &opt1, const Value &opt2 = Value(), const Value &opt3 = Value(), keel::Allocator *mr = nullptr);

/// @brief Justify rows of text container (`strjust(M[, side])`).
/// @param M     2-D char matrix, string array, or cell array of char vectors.
/// @param side  Alignment (`'left'`, `'center'`, or `'right'`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Justified text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value strjust(const Value &M, keel::StringRef side, keel::Allocator *mr = nullptr);

/// @overload
/// @param M     2-D char matrix, string array, or cell array of char vectors.
/// @param side  Optional alignment text (default `'right'`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Justified text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value strjust(const Value &M, const Value &side = Value(), keel::Allocator *mr = nullptr);

/// @brief Reverse character order in text (`reverse(str)`).
/// @param str  Char array, string array, or cell array of char vectors.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Reversed text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value reverse(const Value &str, keel::Allocator *mr = nullptr);

/// @brief Compute length of char or string array elements (`strlength(s)`).
/// @param s   Char array or string array.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Double scalar or array of character lengths.
[[nodiscard]] NUMKIT_STR_API Value strlength(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Count non-overlapping occurrences of pattern(s) in text (`count(str, pat)`).
/// @param str  Text input (char, string array, or cellstr).
/// @param pat  Pattern or array of patterns.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Double scalar or array of occurrence counts.
[[nodiscard]] NUMKIT_STR_API Value count(const Value &str, const Value &pat, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Text input (char, string array, or cellstr).
/// @param pat   Pattern or array of patterns.
/// @param opts  Optional Name-Value options.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Double scalar or array of occurrence counts.
[[nodiscard]] NUMKIT_STR_API Value count(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Find all 1-based starting indices of \p pattern in \p text (`strfind(text, pattern)`).
/// @param text     Text input (char, string array, or cellstr).
/// @param pattern  Substring pattern to locate.
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Double row vector of indices or cell array of index vectors.
[[nodiscard]] NUMKIT_STR_API Value strfind(const Value &text, const Value &pattern, keel::Allocator *mr = nullptr);

/// @overload
/// @param text     Source text or cell/string array.
/// @param pattern  Substring pattern to locate.
/// @param opts     Name-Value options (e.g., `'ForceCellOutput'`).
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Double row vector of indices or cell array of index vectors.
[[nodiscard]] NUMKIT_STR_API Value strfind(const Value &text, const Value &pattern, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Find occurrences of the shorter text inside the longer text (`findstr(s1, s2)`).
/// @param s1  First text scalar.
/// @param s2  Second text scalar.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Double row vector of 1-based match indices.
[[nodiscard]] NUMKIT_STR_API Value findstr(const Value &s1, const Value &s2, keel::Allocator *mr = nullptr);

/// @brief Replace literal occurrences of \p oldStr with \p newStr (`strrep(orig, oldStr, newStr)`).
/// @param orig    Source text or cell array.
/// @param oldStr  Substring or cell array of substrings to replace.
/// @param newStr  Replacement text or cell array.
/// @param mr      Memory resource for output allocation (`nullptr` for process default).
/// @return        Updated text preserving scalar/cell class.
[[nodiscard]] NUMKIT_STR_API Value strrep(const Value &orig, const Value &oldStr, const Value &newStr, keel::Allocator *mr = nullptr);

/// @brief Single-pass left-to-right pattern replacement (`replace(s, oldPat, newPat)`).
/// @param s       Source text scalar.
/// @param oldPat  Pattern or array of patterns to match.
/// @param newPat  Replacement text or 1:1 replacement array.
/// @param mr      Memory resource for output allocation (`nullptr` for process default).
/// @return        Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value replace(const Value &s, const Value &oldPat, const Value &newPat, keel::Allocator *mr = nullptr);

/// @brief Remove all occurrences of pattern(s) from text (`erase(s, pat)`).
/// @param s    Source text or container.
/// @param pat  Pattern or array of patterns to erase.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Updated text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value erase(const Value &s, const Value &pat, keel::Allocator *mr = nullptr);

/// @brief Extract all non-overlapping matches of literal \p pat (`extract(s, pat)`).
/// @param s    Source text scalar.
/// @param pat  Literal pattern to extract.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Column cell array of extracted matches.
[[nodiscard]] NUMKIT_STR_API Value extract(const Value &s, const Value &pat, keel::Allocator *mr = nullptr);

/// @brief Extract substring after a position or pattern (`extractAfter(s, p)`).
/// @param s   Source text or container.
/// @param p   1-based numeric index or substring anchor.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Extracted text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value extractAfter(const Value &s, const Value &p, keel::Allocator *mr = nullptr);

/// @brief Extract substring before a position or pattern (`extractBefore(s, p)`).
/// @param s   Source text or container.
/// @param p   1-based numeric index or substring anchor.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Extracted text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value extractBefore(const Value &s, const Value &p, keel::Allocator *mr = nullptr);

/// @brief Extract substrings between \p start and \p end delimiters (`extractBetween(s, start, end)`).
/// @param s      Source text scalar.
/// @param start  Start position or opening delimiter text.
/// @param end    End position or closing delimiter text.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Column cell array of extracted substrings.
[[nodiscard]] NUMKIT_STR_API Value extractBetween(const Value &s, const Value &start, const Value &end, keel::Allocator *mr = nullptr);

/// @overload
/// @param s          Source text scalar.
/// @param start      Start position or opening delimiter text.
/// @param end        End position or closing delimiter text.
/// @param inclusive  If `true`, include the delimiters themselves.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Column cell array of extracted substrings.
[[nodiscard]] NUMKIT_STR_API Value extractBetween(const Value &s, const Value &start, const Value &end, bool inclusive, keel::Allocator *mr = nullptr);

/// @overload
/// @param s      Source text scalar.
/// @param start  Start position or opening delimiter text.
/// @param end    End position or closing delimiter text.
/// @param opts   Optional `'Boundaries'`, `'inclusive'`/`'exclusive'` pair.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Column cell array of extracted substrings.
[[nodiscard]] NUMKIT_STR_API Value extractBetween(const Value &s, const Value &start, const Value &end, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Insert \p newText after a position or substring (`insertAfter(s, p, newText)`).
/// @param s        Source text or container.
/// @param p        1-based numeric index or substring anchor.
/// @param newText  Text to insert.
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Updated text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value insertAfter(const Value &s, const Value &p, const Value &newText, keel::Allocator *mr = nullptr);

/// @brief Insert \p newText before a position or substring (`insertBefore(s, p, newText)`).
/// @param s        Source text or container.
/// @param p        1-based numeric index or substring anchor.
/// @param newText  Text to insert.
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Updated text preserving container class.
[[nodiscard]] NUMKIT_STR_API Value insertBefore(const Value &s, const Value &p, const Value &newText, keel::Allocator *mr = nullptr);

/// @brief Erase text segments between \p start and \p end (`eraseBetween(s, start, end)`).
/// @param s      Source text scalar.
/// @param start  Start position or opening delimiter text.
/// @param end    End position or closing delimiter text.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value eraseBetween(const Value &s, const Value &start, const Value &end, keel::Allocator *mr = nullptr);

/// @overload
/// @param s          Source text scalar.
/// @param start      Start position or opening delimiter text.
/// @param end        End position or closing delimiter text.
/// @param inclusive  If `true`, also erase the delimiters.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value eraseBetween(const Value &s, const Value &start, const Value &end, bool inclusive, keel::Allocator *mr = nullptr);

/// @overload
/// @param s      Source text scalar.
/// @param start  Start position or opening delimiter text.
/// @param end    End position or closing delimiter text.
/// @param opts   Optional `'Boundaries'`, `'inclusive'`/`'exclusive'` pair.
/// @param mr     Memory resource for output allocation (`nullptr` for process default).
/// @return       Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value eraseBetween(const Value &s, const Value &start, const Value &end, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Replace text segments between \p start and \p end (`replaceBetween(s, start, end, newText)`).
/// @param s        Source text scalar.
/// @param start    Start position or opening delimiter text.
/// @param end      End position or closing delimiter text.
/// @param newText  Replacement text.
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value replaceBetween(const Value &s, const Value &start, const Value &end, const Value &newText, keel::Allocator *mr = nullptr);

/// @overload
/// @param s          Source text scalar.
/// @param start      Start position or opening delimiter text.
/// @param end        End position or closing delimiter text.
/// @param newText    Replacement text.
/// @param inclusive  If `true`, also replace the delimiters.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value replaceBetween(const Value &s, const Value &start, const Value &end, const Value &newText, bool inclusive, keel::Allocator *mr = nullptr);

/// @overload
/// @param s        Source text scalar.
/// @param start    Start position or opening delimiter text.
/// @param end      End position or closing delimiter text.
/// @param newText  Replacement text.
/// @param opts     Optional `'Boundaries'`, `'inclusive'`/`'exclusive'` pair.
/// @param mr       Memory resource for output allocation (`nullptr` for process default).
/// @return         Updated text preserving char/string class.
[[nodiscard]] NUMKIT_STR_API Value replaceBetween(const Value &s, const Value &start, const Value &end, const Value &newText, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

// ── Numeric Formatting & Text Conversions ─────────────────────────────────────

/// @brief Convert numeric array to a character array using default precision (`num2str(x)`).
/// @param x   Numeric scalar, vector, or 2-D matrix (real or complex).
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Formatted char vector or 2-D char matrix.
[[nodiscard]] NUMKIT_STR_API Value num2str(const Value &x, keel::Allocator *mr = nullptr);

/// @overload
/// @param x   Numeric scalar, vector, or 2-D matrix.
/// @param N   Maximum number of significant digits.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Formatted char vector or 2-D char matrix.
[[nodiscard]] NUMKIT_STR_API Value num2str(const Value &x, keel::i32 N, keel::Allocator *mr = nullptr);

/// @overload
/// @param x    Numeric scalar, vector, or 2-D matrix.
/// @param fmt  `printf`-style format specification string.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Formatted char vector or 2-D char matrix.
[[nodiscard]] NUMKIT_STR_API Value num2str(const Value &x, keel::StringRef fmt, keel::Allocator *mr = nullptr);

/// @overload
/// @param x     Numeric scalar, vector, or 2-D matrix.
/// @param spec  Optional integer precision or format string Value.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Formatted char vector or 2-D char matrix.
[[nodiscard]] NUMKIT_STR_API Value num2str(const Value &x, const Value &spec, keel::Allocator *mr = nullptr);

/// @brief Round numbers and convert to a character matrix (`int2str(x)`).
/// @param x   Numeric scalar or 2-D array.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Formatted integer char vector or matrix.
[[nodiscard]] NUMKIT_STR_API Value int2str(const Value &x, keel::Allocator *mr = nullptr);

/// @brief Convert a 2-D array into an evaluable literal string (`mat2str(x)`).
/// @param x   2-D numeric, logical, or char array.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Char vector literal.
[[nodiscard]] NUMKIT_STR_API Value mat2str(const Value &x, keel::Allocator *mr = nullptr);

/// @overload
/// @param x          2-D numeric, logical, or char array.
/// @param precision  Significant-digit precision.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char vector literal.
[[nodiscard]] NUMKIT_STR_API Value mat2str(const Value &x, keel::i32 precision, keel::Allocator *mr = nullptr);

/// @overload
/// @param x     2-D numeric, logical, or char array.
/// @param opt1  Optional precision or `'class'` flag.
/// @param opt2  Optional `'class'` flag or precision.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Char vector literal.
[[nodiscard]] NUMKIT_STR_API Value mat2str(const Value &x, const Value &opt1, const Value &opt2 = Value(), keel::Allocator *mr = nullptr);

/// @brief Parse numeric/complex literals into double or complex array (`str2double(s)`).
/// @param s   Text scalar, string array, or cell array of text.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Parsed double or complex scalar/array (`NaN` for unparseable elements).
[[nodiscard]] NUMKIT_STR_API Value str2double(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Format matrix rows into a string or cell array (`compose(fmt, x)`).
/// @param fmt  Format specification text (`string` yields string array, `char` yields cellstr).
/// @param x    Input numeric, logical, string, or cell matrix.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Formatted string array or cell array.
[[nodiscard]] NUMKIT_STR_API Value compose(const Value &fmt, const Value &x, keel::Allocator *mr = nullptr);

/// @overload
/// @param fmt   Format specification text.
/// @param x     Input matrix.
/// @param opts  Optional additional arguments (reserved for compatibility).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Formatted string array or cell array.
[[nodiscard]] NUMKIT_STR_API Value compose(const Value &fmt, const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @brief Convert character vectors (or cells containing them) to string values (`convertCharsToStrings(x)`).
/// @param x   Input Value.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Converted Value with char vectors replaced by strings.
[[nodiscard]] NUMKIT_STR_API Value convertCharsToStrings(const Value &x, keel::Allocator *mr = nullptr);

/// @overload
/// @param x     Input Value.
/// @param opts  Additional pass-through arguments (reserved for compatibility).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Converted Value.
[[nodiscard]] NUMKIT_STR_API Value convertCharsToStrings(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @overload
/// @param x     First input Value.
/// @param opts  Additional input Values converted into corresponding outputs.
/// @param outs  Output slice receiving converted Values.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void convertCharsToStrings(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @brief Typed multi-output @ref convertCharsToStrings converting \p N inputs to \p N outputs.
/// @tparam N    Output arity (`N >= 1`).
/// @param x     First input Value.
/// @param opts  Additional input Values.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple of \p N converted outputs.
template <keel::usize N> requires (N >= 1u)
[[nodiscard]] inline ValueOut<N> convertCharsToStrings(const Value &x, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; convertCharsToStrings(x, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @brief Convert string values to character vectors or cell arrays (`convertStringsToChars(x)`).
/// @param x   Input Value.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Converted Value with strings replaced by char vectors / cellstr.
[[nodiscard]] NUMKIT_STR_API Value convertStringsToChars(const Value &x, keel::Allocator *mr = nullptr);

/// @overload
/// @param x     Input Value.
/// @param opts  Additional pass-through arguments (reserved for compatibility).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Converted Value.
[[nodiscard]] NUMKIT_STR_API Value convertStringsToChars(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @overload
/// @param x     First input Value.
/// @param opts  Additional input Values converted into corresponding outputs.
/// @param outs  Output slice receiving converted Values.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void convertStringsToChars(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @brief Typed multi-output @ref convertStringsToChars converting \p N inputs to \p N outputs.
/// @tparam N    Output arity (`N >= 1`).
/// @param x     First input Value.
/// @param opts  Additional input Values.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple of \p N converted outputs.
template <keel::usize N> requires (N >= 1u)
[[nodiscard]] inline ValueOut<N> convertStringsToChars(const Value &x, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; convertStringsToChars(x, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @brief Recursively convert strings inside cells and structs to character vectors (`convertContainedStringsToChars(v)`).
/// @param v   Input Value (string, cell, scalar struct, or pass-through).
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Converted Value.
[[nodiscard]] NUMKIT_STR_API Value convertContainedStringsToChars(const Value &v, keel::Allocator *mr = nullptr);

/// @overload
/// @param v     Input Value.
/// @param opts  Additional pass-through arguments (reserved for compatibility).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Converted Value.
[[nodiscard]] NUMKIT_STR_API Value convertContainedStringsToChars(const Value &v, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

/// @overload
/// @param v     First input Value.
/// @param opts  Additional input Values converted into corresponding outputs.
/// @param outs  Output slice receiving converted Values.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void convertContainedStringsToChars(const Value &v, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @brief Typed multi-output @ref convertContainedStringsToChars converting \p N inputs to \p N outputs.
/// @tparam N    Output arity (`N >= 1`).
/// @param v     First input Value.
/// @param opts  Additional input Values.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple of \p N converted outputs.
template <keel::usize N> requires (N >= 1u)
[[nodiscard]] inline ValueOut<N> convertContainedStringsToChars(const Value &v, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; convertContainedStringsToChars(v, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @brief Convert text into valid identifiers (`[N, modified] = makeValidName(s[, opts...])`).
/// @param s     Text scalar, string array, or cell array of text.
/// @param opts  Optional Name-Value options.
/// @param outs  Output slice (`[N]` or `[N, modified]`).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void makeValidName(const Value &s, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @overload
/// @param s     Text scalar, string array, or cell array of text.
/// @param opts  Optional Name-Value options.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Sanitized identifier(s) matching \p s shape and container class.
[[nodiscard]] inline Value makeValidName(const Value &s, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value out; makeValidName(s, opts, keel::MutArrayRef<Value>(&out, 1u), mr); return out;
}

/// @brief Typed multi-output @ref makeValidName returning `[N]` or `[N, modified]`.
/// @tparam N    Output arity in `[1, 2]`.
/// @param s     Text scalar, string array, or cell array of text.
/// @param opts  Optional Name-Value options.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple `{N[, modified]}`.
template <keel::usize N> requires (N >= 1u && N <= 2u)
[[nodiscard]] inline ValueOut<N> makeValidName(const Value &s, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; makeValidName(s, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

// ── Base & Hexadecimal Conversions ────────────────────────────────────────────

/// @brief Convert non-negative integers to binary char matrix (`dec2bin(d, minDigits)`).
/// @param d          Non-negative numeric array.
/// @param minDigits  Minimum binary digit width per row.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char matrix of `'0'`/`'1'` rows.
[[nodiscard]] NUMKIT_STR_API Value dec2bin(const Value &d, keel::i32 minDigits, keel::Allocator *mr = nullptr);

/// @overload
/// @param d          Non-negative numeric array.
/// @param minDigits  Optional scalar minimum binary digit width.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char matrix of `'0'`/`'1'` rows.
[[nodiscard]] NUMKIT_STR_API Value dec2bin(const Value &d, const Value &minDigits = Value(), keel::Allocator *mr = nullptr);

/// @brief Convert non-negative integers to uppercase hexadecimal char matrix (`dec2hex(d, minDigits)`).
/// @param d          Non-negative numeric array.
/// @param minDigits  Minimum hex digit width per row.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char matrix of hexadecimal rows.
[[nodiscard]] NUMKIT_STR_API Value dec2hex(const Value &d, keel::i32 minDigits, keel::Allocator *mr = nullptr);

/// @overload
/// @param d          Non-negative numeric array.
/// @param minDigits  Optional scalar minimum hex digit width.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char matrix of hexadecimal rows.
[[nodiscard]] NUMKIT_STR_API Value dec2hex(const Value &d, const Value &minDigits = Value(), keel::Allocator *mr = nullptr);

/// @brief Convert non-negative integers to base-`base` char matrix (`dec2base(d, base[, minDigits])`).
/// @param d          Non-negative numeric array.
/// @param base       Target radix in `[2, 36]`.
/// @param minDigits  Optional minimum digit width per row.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char matrix of base-\p base digit rows.
[[nodiscard]] NUMKIT_STR_API Value dec2base(const Value &d, keel::i32 base, keel::i32 minDigits = 0, keel::Allocator *mr = nullptr);

/// @overload
/// @param d          Non-negative numeric array.
/// @param base       Target radix scalar in `[2, 36]`.
/// @param minDigits  Optional scalar minimum digit width.
/// @param mr         Memory resource for output allocation (`nullptr` for process default).
/// @return           Char matrix of base-\p base digit rows.
[[nodiscard]] NUMKIT_STR_API Value dec2base(const Value &d, const Value &base, const Value &minDigits = Value(), keel::Allocator *mr = nullptr);

/// @brief Parse base-`base` digit text into double values (`base2dec(s, base)`).
/// @param s     Text scalar or char matrix of base-\p base digits.
/// @param base  Source radix in `[2, 36]`.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Parsed double scalar or column vector.
[[nodiscard]] NUMKIT_STR_API Value base2dec(const Value &s, keel::i32 base, keel::Allocator *mr = nullptr);

/// @overload
/// @param s     Text scalar or char matrix of base-\p base digits.
/// @param base  Source radix scalar in `[2, 36]`.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Parsed double scalar or column vector.
[[nodiscard]] NUMKIT_STR_API Value base2dec(const Value &s, const Value &base, keel::Allocator *mr = nullptr);

/// @brief Parse binary digit text into double values (`bin2dec(s)`).
/// @param s   Text scalar, char matrix, string array, or cellstr of binary strings.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Parsed double scalar or array.
[[nodiscard]] NUMKIT_STR_API Value bin2dec(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Parse hexadecimal digit text into double values (`hex2dec(s)`).
/// @param s   Text scalar, char matrix, string array, or cellstr of hex strings.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Parsed double scalar or array.
[[nodiscard]] NUMKIT_STR_API Value hex2dec(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Convert IEEE-754 hex bitstrings to double precision values (`hex2num(s)`).
/// @param s   Hex text scalar, char matrix, string array, or cellstr.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Decoded double scalar or array.
[[nodiscard]] NUMKIT_STR_API Value hex2num(const Value &s, keel::Allocator *mr = nullptr);

/// @brief Convert floating-point values to lowercase IEEE-754 hex bitstrings (`num2hex(x)`).
/// @param x   Single- or double-precision floating-point array.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    `numel(x)` x `8|16` char matrix.
[[nodiscard]] NUMKIT_STR_API Value num2hex(const Value &x, keel::Allocator *mr = nullptr);

// ── Regular Expressions ───────────────────────────────────────────────────────

/// @brief Match regular expression case-sensitively (`[...] = regexp(str, pat[, options])`).
/// @param str   Input text scalar.
/// @param pat   Regular expression pattern.
/// @param opts  Optional output selector (`'start'`, `'end'`, `'tokenExtents'`, `'match'`, `'tokens'`, `'names'`, `'split'`) and/or `'once'`.
/// @param outs  Output slice receiving up to 7 requested outputs.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void regexp(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Input text scalar.
/// @param pat   Regular expression pattern.
/// @param opts  Optional output selector and/or `'once'`.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Requested single regex output.
[[nodiscard]] inline Value regexp(const Value &str, const Value &pat, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value out; regexp(str, pat, opts, keel::MutArrayRef<Value>(&out, 1u), mr); return out;
}

/// @brief Typed multi-output @ref regexp returning 1 to 7 regex result fields.
/// @tparam N    Output arity in `[1, 7]`.
/// @param str   Input text scalar.
/// @param pat   Regular expression pattern.
/// @param opts  Optional output selector and/or `'once'`.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple of \p N regex outputs.
template <keel::usize N> requires (N >= 1u && N <= 7u)
[[nodiscard]] inline ValueOut<N> regexp(const Value &str, const Value &pat, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; regexp(str, pat, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @brief Match regular expression case-insensitively (`[...] = regexpi(str, pat[, options])`).
/// @param str   Input text scalar.
/// @param pat   Regular expression pattern.
/// @param opts  Optional output selector and/or `'once'`.
/// @param outs  Output slice receiving up to 7 requested outputs.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
NUMKIT_STR_API void regexpi(const Value &str, const Value &pat, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Input text scalar.
/// @param pat   Regular expression pattern.
/// @param opts  Optional output selector and/or `'once'`.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Requested single case-insensitive regex output.
[[nodiscard]] inline Value regexpi(const Value &str, const Value &pat, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value out; regexpi(str, pat, opts, keel::MutArrayRef<Value>(&out, 1u), mr); return out;
}

/// @brief Typed multi-output @ref regexpi returning 1 to 7 regex result fields.
/// @tparam N    Output arity in `[1, 7]`.
/// @param str   Input text scalar.
/// @param pat   Regular expression pattern.
/// @param opts  Optional output selector and/or `'once'`.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Structured tuple of \p N regex outputs.
template <keel::usize N> requires (N >= 1u && N <= 7u)
[[nodiscard]] inline ValueOut<N> regexpi(const Value &str, const Value &pat, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr) {
    Value buf[N]; regexpi(str, pat, opts, keel::MutArrayRef<Value>(buf, N), mr); return moveValueOut<N>(buf);
}

/// @brief Compute a single output mode across all regex matches.
/// @param s           Input text scalar.
/// @param pat         Regular expression pattern.
/// @param option      Output selector (`'start'`, `'end'`, `'tokenExtents'`, `'match'`, `'tokens'`, `'names'`, `'split'`).
/// @param ignoreCase  Whether ASCII case is ignored.
/// @param mr          Memory resource for output allocation (`nullptr` for process default).
/// @return            Match output Value.
[[nodiscard]] NUMKIT_STR_API Value regexpFind(const Value &s, const Value &pat, keel::StringRef option = {}, bool ignoreCase = false, keel::Allocator *mr = nullptr);

/// @brief Compute a single output mode for the first regex match (`'once'`).
/// @param s           Input text scalar.
/// @param pat         Regular expression pattern.
/// @param option      Output selector (`'start'`, `'end'`, `'tokenExtents'`, `'match'`, `'tokens'`, `'names'`, `'split'`).
/// @param ignoreCase  Whether ASCII case is ignored.
/// @param mr          Memory resource for output allocation (`nullptr` for process default).
/// @return            First-match output Value.
[[nodiscard]] NUMKIT_STR_API Value regexpFindOnce(const Value &s, const Value &pat, keel::StringRef option = {}, bool ignoreCase = false, keel::Allocator *mr = nullptr);

/// @brief Replace regular expression matches in text (`regexprep(str, pat, rep[, ...])`).
/// @param str         Source text scalar or cell array of strings.
/// @param pat         Pattern or cell array of patterns.
/// @param rep         Replacement template or cell array of replacement templates.
/// @param ignoreCase  Whether ASCII case is ignored.
/// @param once        If `true`, replace only the first match per pattern.
/// @param mr          Memory resource for output allocation (`nullptr` for process default).
/// @return            Replaced char vector or cell array.
[[nodiscard]] NUMKIT_STR_API Value regexprep(const Value &str, const Value &pat, const Value &rep, bool ignoreCase, bool once = false, keel::Allocator *mr = nullptr);

/// @overload
/// @param str   Source text scalar or cell array of strings.
/// @param pat   Pattern or cell array of patterns.
/// @param rep   Replacement template or cell array of replacement templates.
/// @param opts  Optional `'ignorecase'` and `'once'` flags.
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Replaced char vector or cell array.
[[nodiscard]] NUMKIT_STR_API Value regexprep(const Value &str, const Value &pat, const Value &rep, keel::ArrayRef<Value> opts = {}, keel::Allocator *mr = nullptr);

/// @brief Escape literal text or convert wildcard patterns to regex (`regexptranslate(op, str)`).
/// @param op   Translation mode (`'escape'` or `'wildcard'`).
/// @param str  Source literal or wildcard string.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Translated regex pattern char vector.
[[nodiscard]] NUMKIT_STR_API Value regexptranslate(keel::StringRef op, keel::StringRef str, keel::Allocator *mr = nullptr);

/// @overload
/// @param op   Translation mode (`'escape'` or `'wildcard'`).
/// @param str  Source text Value.
/// @param mr   Memory resource for output allocation (`nullptr` for process default).
/// @return     Translated regex pattern char vector.
[[nodiscard]] NUMKIT_STR_API Value regexptranslate(keel::StringRef op, const Value &str, keel::Allocator *mr = nullptr);

/// @overload
/// @param op    Translation mode Value (`'escape'` or `'wildcard'`).
/// @param str   Source text Value.
/// @param opt3  Optional third argument (reserved for compatibility).
/// @param mr    Memory resource for output allocation (`nullptr` for process default).
/// @return      Translated regex pattern char vector.
[[nodiscard]] NUMKIT_STR_API Value regexptranslate(const Value &op, const Value &str, const Value &opt3 = Value(), keel::Allocator *mr = nullptr);

/// @brief Validate regular expression pattern syntax, throwing `Error` if invalid.
/// @param pattern     Regular expression pattern string.
/// @param ignoreCase  Whether ASCII case is ignored.
/// @param mr          Scratch allocator (`nullptr` for default).
NUMKIT_STR_API void regexValidate(keel::StringRef pattern, bool ignoreCase = false, keel::Allocator *mr = nullptr);

/// @brief Test whether \p pattern matches anywhere in \p text.
/// @param text        Input text string.
/// @param pattern     Regular expression pattern string.
/// @param ignoreCase  Whether ASCII case is ignored.
/// @param mr          Scratch allocator (`nullptr` for default).
/// @return            `true` if \p pattern matches anywhere in \p text.
[[nodiscard]] NUMKIT_STR_API bool regexSearch(keel::StringRef text, keel::StringRef pattern, bool ignoreCase = false, keel::Allocator *mr = nullptr);

/// @brief Vectorize an expression text by inserting elementwise dots (`vectorize(s)`).
/// @param x   Character vector, string scalar, or numeric code array.
/// @param mr  Memory resource for output allocation (`nullptr` for process default).
/// @return    Vectorized expression text.
[[nodiscard]] NUMKIT_STR_API Value vectorize(const Value &x, keel::Allocator *mr = nullptr);

/// @}

} // namespace numkit::str
