// src/str_regex_internal.hpp
//
// Private shared configuration and compilation helpers for str regex TUs.
#pragma once

#include <keel/array.h>
#include <keel/core.h>
#include <keel/ref.h>
#include <keel/regex/regex.h>
#include <keel/string.h>

#include <numkit/value/value.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str::detail {

struct MatlabRegexConfig {
    keel::regex::RegexOptions reOpts;
    keel::regex::ReplaceOptions repOpts;
    bool forceCellOutput = false;
    keel::SmallArray<keel::String, 8> outKeys;

    explicit MatlabRegexConfig(keel::Allocator *mr = nullptr)
        : outKeys(mr)
    {
        reOpts.dot_all = true;
        reOpts.no_empty_match = true;
        repOpts.matlab_mode = true;
    }
};

keel::regex::Regex compileMatlabRegex(keel::StringRef pat,
                                      const keel::regex::RegexOptions &opts,
                                      keel::StringRef fnName,
                                      keel::Allocator *alloc);

void parseMatlabRegexOptions(keel::ArrayRef<Value> opts,
                             bool defaultIgnoreCase,
                             bool forReplace,
                             keel::StringRef fnName,
                             keel::Allocator *salloc,
                             MatlabRegexConfig &out);

inline Value charOrEmpty0(keel::StringRef s, keel::Allocator *mr)
{
    if (s.empty())
        return Value::matrix(0u, 0u, ValueType::CHAR, mr);
    return Value::fromString(s, mr);
}

inline Value textScalarOut(keel::StringRef s, bool asString, keel::Allocator *mr)
{
    return asString ? numkit::strings::scalar(s, mr) : charOrEmpty0(s, mr);
}

} // namespace numkit::str::detail
