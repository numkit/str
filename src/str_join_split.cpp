// src/str_join_split.cpp
//
// String concatenation, tokenization, and text construction.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/utf8.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/dims_args.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str {

namespace {

keel::StringRef stripTrailingAsciiWs(keel::StringRef s) noexcept
{
    keel::usize end = s.size();
    while (end > 0u && keel::is_ascii_space(s[end - 1u])) {
        --end;
    }
    return s.substr(0u, end);
}

Value makeCharText(keel::StringRef s, keel::Allocator *mr)
{
    return s.empty() ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
                     : Value::fromString(s, mr);
}

keel::StringRef extractPartElem(const Value &p, keel::usize idx,
                                bool stripCharWs, bool &isMiss)
{
    if (p.isString()) {
        const keel::usize i = (p.numel() == 1u) ? 0u : idx;
        if (strings::isMissing(p, i)) {
            isMiss = true;
            return {};
        }
        return strings::elemRef(p, i);
    }
    if (p.isCell()) {
        const keel::usize i = (p.numel() == 1u) ? 0u : idx;
        const Value &elem = cells::at(p, i);
        if (elem.isString() && strings::isMissing(elem, 0u)) {
            isMiss = true;
            return {};
        }
        return elem.asStringRef();
    }
    keel::StringRef ref = p.asStringRef();
    return stripCharWs ? stripTrailingAsciiWs(ref) : ref;
}

Value concatTextImpl(keel::ArrayRef<Value> parts, bool stripCharTrailingWs,
                     keel::StringRef fn, keel::Allocator *mr)
{
    bool anyString = false;
    bool anyCell = false;
    bool hasArrayShape = false;
    Dims targetDims(1u, 1u);

    keel::for_each(parts, [&](const Value &p) {
        if (p.isString()) {
            anyString = true;
        }
        if (p.isCell()) {
            anyCell = true;
        }
        if ((p.isCell() || p.isString()) && p.numel() != 1u) {
            if (!hasArrayShape) {
                targetDims = p.dims();
                hasArrayShape = true;
            } else if (p.dims() != targetDims) {
                throw Error("Inputs must have the same size or be scalar.",
                            0, 0, fn, "", "numkit:strcat:sizeMismatch");
            }
        }
    });

    const bool doStrip = stripCharTrailingWs;
    if (anyString) {
        Value out = hasArrayShape
            ? detail::stringArrayForDims(targetDims, mr)
            : strings::array(1u, 1u, mr);
        const keel::usize n = out.numel();
        for (keel::usize i = 0u; i < n; ++i) {
            keel::String acc;
            bool isMiss = false;
            for (const Value &p : parts) {
                const keel::StringRef s = extractPartElem(p, i, doStrip, isMiss);
                if (isMiss) {
                    break;
                }
                acc.append(s);
            }
            if (isMiss) {
                strings::setMissing(out, i);
            } else {
                strings::elemSet(out, i, acc);
            }
        }
        return out;
    }

    if (anyCell) {
        Value out = hasArrayShape
            ? detail::cellForDims(targetDims, mr)
            : cells::create(1u, 1u, mr);
        const keel::usize n = out.numel();
        for (keel::usize i = 0u; i < n; ++i) {
            keel::String acc;
            bool isMiss = false;
            for (const Value &p : parts) {
                acc.append(extractPartElem(p, i, doStrip, isMiss));
            }
            cells::atMut(out, i) = makeCharText(acc.as_ref(), mr);
        }
        return out;
    }

    keel::String result;
    bool unusedMiss = false;
    keel::for_each(parts, [&](const Value &p) {
        result.append(extractPartElem(p, 0u, doStrip, unusedMiss));
    });
    return makeCharText(result.as_ref(), mr);
}

} // namespace

Value strcat(keel::ArrayRef<Value> parts, keel::Allocator *mr)
{
    if (parts.empty()) {
        return Value::matrix(0u, 0u, ValueType::CHAR, mr);
    }
    return concatTextImpl(parts, true, "strcat", mr);
}

Value append(keel::ArrayRef<Value> parts, keel::Allocator *mr)
{
    argcheck::checkNargin(parts.size(), 1u, "append");
    return concatTextImpl(parts, false, "append", mr);
}

void strtok(const Value &str, const Value &delimVal,
            keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    const bool isStr = str.isString();
    if (isStr && strings::isMissing(str, 0u)) {
        if (!outs.empty()) {
            outs[0] = strings::missing(mr);
        }
        if (outs.size() >= 2u) {
            outs[1] = strings::missing(mr);
        }
        return;
    }
    const keel::String delim = (!delimVal.isUnset())
        ? delimVal.toString()
        : keel::String::from(" \t\r\n\f\v");
    const keel::StringRef delimRef = delim.as_ref();
    const keel::StringRef s = str.asStringRef();
    auto isDelim = [&](char c) { return delimRef.find(c) != keel::kInvalidIndex; };

    keel::usize start = 0u;
    while (start < s.size() && isDelim(s[start])) {
        ++start;
    }
    keel::usize end = start;
    while (end < s.size() && !isDelim(s[end])) {
        ++end;
    }

    auto makeTokOut = [&](keel::StringRef r) -> Value {
        if (isStr) {
            return strings::scalar(r, mr);
        }
        return makeCharText(r, mr);
    };
    if (!outs.empty()) {
        outs[0] = makeTokOut(s.substr(start, end - start));
    }
    if (outs.size() >= 2u) {
        outs[1] = makeTokOut(
            end < s.size() ? s.substr(end, s.size() - end) : keel::StringRef("", 0u));
    }
}

Value blanks(keel::usize n, keel::Allocator *mr)
{
    keel::String s;
    s.resize(n, ' ');
    return Value::fromString(s, mr);
}

Value blanks(const Value &n, keel::Allocator *mr)
{
    return blanks(argcheck::arrayDim(n, "blanks"), mr);
}

Value newline(keel::Allocator *mr)
{
    return Value::fromString("\n", mr);
}

Value stringsND(keel::ArrayRef<keel::usize> dims, keel::Allocator *mr)
{
    const keel::usize ndim = dims.size();
    if (ndim == 0u) {
        return strings::scalar("", mr);
    }
    const keel::usize r = dims[0];
    const keel::usize c = (ndim >= 2u) ? dims[1] : r;
    keel::usize p = 0u;
    if (ndim >= 3u) {
        p = 1u;
        for (keel::usize i = 2u; i < ndim; ++i) {
            p *= dims[i];
        }
    }
    auto v = (p == 0u) ? strings::array(r, c, mr)
                       : strings::array3D(r, c, p, mr);
    for (keel::usize i = 0u; i < v.numel(); ++i) {
        strings::elemSet(v, i, "");
    }
    return v;
}

Value strings(keel::ArrayRef<Value> dimsArgs, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto d = parseDimsArgsND(dimsArgs, "strings", scratch.allocator());
    return stringsND(keel::ArrayRef<keel::usize>(d.data(), d.size()), mr);
}

} // namespace numkit::str
