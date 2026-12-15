// src/str_internal.hpp
//
// Private shared helpers for numkit_str translation units.
#pragma once

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/str.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str::detail {

inline keel::usize matchDelimAt(keel::StringRef s,
                                keel::usize i,
                                keel::ArrayRef<keel::String> delims)
{
    keel::usize best = 0u;
    const keel::StringRef tail = s.substr(i);
    for (const auto &d : delims) {
        if (!d.empty() && d.size() > best && tail.starts_with(d.as_ref())) {
            best = d.size();
        }
    }
    return best;
}

inline Value strsplitImpl(keel::StringRef s,
                          keel::ArrayRef<keel::String> delims,
                          bool collapse,
                          keel::Allocator *mr,
                          keel::Array<keel::String> *matchesOut = nullptr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto *salloc = scratch.allocator();
    keel::Array<keel::String> parts(salloc);
    keel::String current(salloc);
    const keel::usize n = s.size();
    keel::usize i = 0u;
    while (i < n) {
        const keel::usize mlen = matchDelimAt(s, i, delims);
        if (mlen > 0u) {
            parts.push_back(keel::move(current));
            current = keel::String(salloc);
            const keel::usize matchStart = i;
            i += mlen;
            if (collapse) {
                keel::usize m2 = 0u;
                while (i < n && (m2 = matchDelimAt(s, i, delims)) > 0u) {
                    i += m2;
                }
            }
            if (matchesOut) {
                matchesOut->push_back(
                    keel::String::from(s.substr(matchStart, i - matchStart), matchesOut->allocator()));
            }
        } else {
            current.push_back(s[i++]);
        }
    }
    parts.push_back(keel::move(current));
    auto c = numkit::cells::create(1u, parts.size(), mr);
    for (keel::usize k = 0u; k < parts.size(); ++k) {
        numkit::cells::atMut(c, k) = Value::fromString(parts[k], mr);
    }
    return c;
}

inline void appendDefaultWhitespace(keel::Array<keel::String> &delims)
{
    const char ws[] = {' ', '\t', '\n', '\r', '\f', '\v'};
    for (char w : ws) {
        delims.push_back(keel::String(keel::StringRef(&w, 1u), delims.allocator()));
    }
}

inline void appendDelims(const Value &delim, keel::Array<keel::String> &delims)
{
    if (delim.isCell()) {
        for (keel::usize i = 0u; i < delim.numel(); ++i) {
            delims.push_back(numkit::cells::at(delim, i).toString(delims.allocator()));
        }
    } else {
        delims.push_back(delim.toString(delims.allocator()));
    }
}

inline void collectMatchPatterns(const Value &pat, keel::Array<keel::String> &out)
{
    if (pat.isCell()) {
        for (keel::usize i = 0u; i < pat.numel(); ++i) {
            out.push_back(numkit::cells::at(pat, i).toString(out.allocator()));
        }
    } else if (pat.isString() && pat.numel() != 1u) {
        for (keel::usize i = 0u; i < pat.numel(); ++i) {
            if (!numkit::strings::isMissing(pat, i))
                out.push_back(keel::String::from(numkit::strings::elemRef(pat, i), out.allocator()));
        }
    } else {
        out.push_back(pat.toString(out.allocator()));
    }
}

template <class Op>
inline Value mapStringCell(const Value &s, Op op, keel::Allocator *mr)
{
    const keel::usize r = keel::as<keel::usize>(s.dims().rows());
    const keel::usize c = keel::as<keel::usize>(s.dims().cols());
    auto out = numkit::cells::create(r, c, mr);
    const keel::usize n = s.numel();
    for (keel::usize i = 0u; i < n; ++i) {
        numkit::cells::atMut(out, i) = Value::fromString(op(numkit::cells::at(s, i).asStringRef()), mr);
    }
    return out;
}

template <class Op>
inline Value mapStringPreserveClass(const Value &s, Op op, keel::Allocator *mr)
{
    if (s.isCell()) {
        return mapStringCell(s, op, mr);
    }
    if (s.isString()) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        Value out = numkit::strings::array(r, c, mr);
        const keel::usize n = s.numel();
        for (keel::usize i = 0u; i < n; ++i) {
            if (numkit::strings::isMissing(s, i))
                numkit::strings::setMissing(out, i);
            else
                numkit::strings::elemSet(out, i, op(numkit::strings::elemRef(s, i)));
        }
        return out;
    }
    return Value::fromString(op(s.asStringRef()), mr);
}

inline Value strfindOne(keel::StringRef ss, keel::StringRef pp, keel::Allocator *mr)
{
    if (pp.empty()) {
        return Value::Empty;
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::usize> hits(scratch.allocator());
    keel::usize pos = 0u;
    while (pos <= ss.size()) {
        const keel::usize rel = ss.substr(pos).find(pp);
        if (rel == keel::kInvalidIndex) {
            break;
        }
        const keel::usize hit = pos + rel;
        hits.push_back(hit);
        pos = hit + 1u;
    }
    if (hits.empty()) {
        return Value::Empty;
    }
    return fromIndices0Based(hits.as_ref(), true, mr);
}

inline Value stringArrayForDims(const Dims &d, keel::Allocator *mr)
{
    keel::usize arr[Dims::kMaxRank];
    for (keel::i32 i = 0; i < d.ndim(); ++i) arr[i] = d.dim(i);
    return numkit::strings::arrayND(arr, d.ndim(), mr);
}

inline Value cellForDims(const Dims &d, keel::Allocator *mr)
{
    keel::usize arr[Dims::kMaxRank];
    for (keel::i32 i = 0; i < d.ndim(); ++i) arr[i] = d.dim(i);
    return numkit::cells::createND(arr, d.ndim(), mr);
}

} // namespace numkit::str::detail
