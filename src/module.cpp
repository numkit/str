// src/module.cpp
//
// Global registration table for numkit_str builtins via compile-time sys::entry.

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/ref.h>

#include <numkit/str.hpp>
#include <numkit/sys/bind.hpp>
#include <numkit/sys/plugin.hpp>
#include <numkit/value/datatypes.hpp>
#include <numkit/value/text_format.hpp>

namespace numkit::str {
namespace {

using sys::entry;
using sys::entryMulti;
using sys::entryMultiOpts;
using sys::entryN;
using sys::entryOpts;

void rt_sscanf(const Value &str,
               const Value &fmt,
               keel::ArrayRef<Value> opts,
               keel::MutArrayRef<Value> outs,
               keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<Value> fullArgs(scratch.allocator());
    fullArgs.reserve(2u + opts.size());
    fullArgs.push_back(str);
    fullArgs.push_back(fmt);
    keel::for_each(opts, [&](const Value &v) { fullArgs.push_back(v); });
    ::numkit::sscanf(fullArgs.as_ref(), outs, mr);
}

using MakeValidNameFn = void (*)(const Value &, keel::ArrayRef<Value>,
                                 keel::MutArrayRef<Value>, keel::Allocator *);

static constexpr BuiltinEntry kStrEntries[] = {
    entry<"sprintf", &::numkit::sprintfCall, 1u>(),
    entry<"sscanf", &rt_sscanf, 2u, 4u>(),
    entry<"convertContainedStringsToChars", &convertContainedStringsToChars>(),
    entryN<"num2str", 1u, 2u, &num2str>(),
    entry<"int2str", &int2str>(),
    entryOpts<"validatestring", 2u, 2u, &validatestring>(),
    entry<"str2double", &str2double>(),
    entryOpts<"string", 0u, 0u, &::numkit::string>(),
    entryOpts<"char", 1u, 1u, &::numkit::charArray>(),
    entry<"strcmp", &strcmp>(),
    entry<"strcmpi", &strcmpi>(),
    entry<"strmatch", &strmatch, 2u>(),
    entry<"upper", &upper>(),
    entry<"lower", &lower>(),
    entry<"strtrim", &strtrim>(),
    entryMultiOpts<"strsplit", 1u, 1u, 2u, &strsplit>(),
    entryOpts<"strcat", 0u, 0u, &strcat>(),
    entry<"strlength", &strlength>(),
    entry<"strrep", &strrep>(),
    entryOpts<"contains", 2u, 2u, &contains>(),
    entryOpts<"startsWith", 2u, 2u, &startsWith>(),
    entryOpts<"endsWith", 2u, 2u, &endsWith>(),
    entry<"extractafter", &extractAfter>(),
    entry<"extractbefore", &extractBefore>(),
    entryOpts<"extractbetween", 3u, 3u, &extractBetween>(),
    entryOpts<"erasebetween", 3u, 3u, &eraseBetween>(),
    entry<"insertafter", &insertAfter>(),
    entry<"insertbefore", &insertBefore>(),
    entryOpts<"replacebetween", 4u, 4u, &replaceBetween>(),
    entryN<"strncmp", 3u, 3u, &strncmp>(),
    entryN<"strncmpi", 3u, 3u, &strncmpi>(),
    entry<"strfind", &strfind>(),
    entryN<"blanks", 1u, 1u, &blanks>(),
    entry<"newline", &newline>(),
    entryOpts<"strings", 0u, 0u, &strings>(),
    entryOpts<"compose", 2u, 2u, &compose>(),
    entryN<"strjust", 1u, 2u, &strjust>(),
    entry<"extract", &extract>(),
    entryN<"split", 1u, 3u, &split>(),
    entryN<"join", 1u, 3u, &join>(),
    entry<"deblank", &deblank>(),
    entryN<"mat2str", 1u, 3u, &mat2str>(),
    entryN<"strjoin", 1u, 2u, &strjoin>(),
    entryMulti<"strtok", 1u, 2u, 2u, &strtok>(),
    entryOpts<"append", 0u, 0u, &append>(),
    entryOpts<"count", 2u, 2u, &count>(),
    entry<"erase", &erase>(),
    entry<"replace", &replace>(),
    entry<"reverse", &reverse>(),
    entry<"splitlines", &splitlines>(),
    entryN<"pad", 1u, 4u, &pad>(),
    entryN<"strip", 1u, 3u, &strip>(),
    entryOpts<"matches", 2u, 2u, &matches>(),
    entryOpts<"convertCharsToStrings", 1u, 1u, &convertCharsToStrings>(),
    entryOpts<"convertStringsToChars", 1u, 1u, &convertStringsToChars>(),
    entry<"isstringscalar", &isstringscalar>(),
    entry<"isStringScalar", &isstringscalar>(),
    entryN<"isstrprop", 2u, 2u, &isstrprop>(),
    entry<"isletter", &isletter>(),
    entry<"isspace", &isspace>(),
    entry<"extractAfter", &extractAfter>(),
    entry<"extractBefore", &extractBefore>(),
    entryOpts<"extractBetween", 3u, 3u, &extractBetween>(),
    entry<"insertAfter", &insertAfter>(),
    entry<"insertBefore", &insertBefore>(),
    entryOpts<"eraseBetween", 3u, 3u, &eraseBetween>(),
    entryOpts<"replaceBetween", 4u, 4u, &replaceBetween>(),
    entryN<"dec2bin", 1u, 2u, &dec2bin>(),
    entryN<"dec2hex", 1u, 2u, &dec2hex>(),
    entryN<"dec2base", 2u, 3u, &dec2base>(),
    entryN<"base2dec", 2u, 2u, &base2dec>(),
    entry<"bin2dec", &bin2dec>(),
    entry<"hex2dec", &hex2dec>(),
    entry<"hex2num", &hex2num>(),
    entry<"num2hex", &num2hex>(),
    entryMultiOpts<"regexp", 2u, 2u, 7u, &regexp>(),
    entryMultiOpts<"regexpi", 2u, 2u, 7u, &regexpi>(),
    entryOpts<"regexprep", 3u, 3u, &regexprep>(),
    entryN<"regexptranslate", 2u, 3u, &regexptranslate>(),
    entryOpts<"setstr", 1u, 1u, &::numkit::charArray>(),
    entryOpts<"strvcat", 0u, 0u, &::numkit::strvcat>(),
    entry<"findstr", &findstr>(),
    sys::entryMultiOpts<"makeValidName", 1u, 2u, static_cast<MakeValidNameFn>(&makeValidName)>(),
};

static constexpr BuiltinEntry kLangStrEntries[] = {
    sys::entryMultiOpts<"makeValidName", 1u, 2u, static_cast<MakeValidNameFn>(&makeValidName)>(),
};

static constexpr HelpItem kStrHelp[] = {
    {"strcmp", "strcmp(S1, S2)", "Compare text for equality"},
    {"strcmpi", "strcmpi(S1, S2)", "Compare text ignoring ASCII case"},
    {"strncmp", "strncmp(S1, S2, N)", "Compare leading N characters"},
    {"strncmpi", "strncmpi(S1, S2, N)", "Compare leading N characters ignoring case"},
    {"contains", "contains(STR, PAT)", "True if pattern is in text"},
    {"startsWith", "startsWith(STR, PAT)", "True if text starts with pattern"},
    {"endsWith", "endsWith(STR, PAT)", "True if text ends with pattern"},
    {"matches", "matches(STR, PAT)", "True if text matches pattern"},
    {"strfind", "strfind(STR, PAT)", "Find substring occurrences"},
    {"strrep", "strrep(STR, OLD, NEW)", "Replace substring"},
    {"sprintf", "sprintf(FORMAT, A, ...)", "Format data into char vector"},
    {"sscanf", "sscanf(STR, FORMAT)", "Scan formatted data from text"},
    {"strsplit", "strsplit(STR, DELIM)", "Split text at delimiter"},
    {"strjoin", "strjoin(C, DELIM)", "Join cellstr elements"},
    {"strtrim", "strtrim(STR)", "Strip leading and trailing whitespace"},
    {"lower", "lower(STR)", "Convert text to lowercase"},
    {"upper", "upper(STR)", "Convert text to uppercase"},
    {"num2str", "num2str(A, [PREC])", "Convert numbers to text"},
    {"str2double", "str2double(STR)", "Convert text to double precision"},
    {"regexp", "regexp(STR, EXPR)", "Match regular expression"},
    {"regexpi", "regexpi(STR, EXPR)", "Case-insensitive regex match"},
    {"regexprep", "regexprep(STR, EXPR, REP)", "Replace regex matches"},
};

} // namespace

void install(PluginContext &ctx)
{
    ctx.registerFunctions("str", keel::ArrayRef<BuiltinEntry>(kStrEntries));
    ctx.registerFunctions("", keel::ArrayRef<BuiltinEntry>(kStrEntries));
    ctx.registerFunctions("lang", keel::ArrayRef<BuiltinEntry>(kLangStrEntries));
    ctx.registerFunctions("matlab.lang", keel::ArrayRef<BuiltinEntry>(kLangStrEntries));
    ctx.registerHelpTopic("strfun", "Character and string manipulation.",
                          false, keel::ArrayRef<HelpItem>(kStrHelp));
}

} // namespace numkit::str
