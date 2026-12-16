// src/str_split_join.cpp
//
// String joining, splitting, and line splitting operations.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/regex/regex.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str {

namespace {

Value makeCharPart(keel::StringRef s, keel::Allocator *mr)
{
    return s.empty() ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
                     : Value::fromString(s, mr);
}

void splitKeepEmpty(keel::StringRef s, keel::StringRef delim,
                    keel::Array<keel::StringRef> &out)
{
    if (delim.empty()) {
        out.push_back(s);
        return;
    }
    keel::usize pos = 0u;
    while (true) {
        const keel::usize rel = s.substr(pos, s.size() - pos).find(delim);
        if (rel == keel::kInvalidIndex) {
            out.push_back(s.substr(pos, s.size() - pos));
            break;
        }
        out.push_back(s.substr(pos, rel));
        pos += rel + delim.size();
    }
}

keel::usize parsePositiveDim(const Value &dimVal, keel::StringRef fn)
{
    if (!dimVal.isScalar() || dimVal.isComplex() ||
        (!dimVal.isNumeric() && !dimVal.isLogical())) {
        throw Error("Dimension argument must be a positive integer scalar.",
                    0, 0, fn, "", "numkit:str:badDim");
    }
    const keel::f64 d = dimVal.toScalar();
    if (!keel::is_finite(d) || d < 1.0 || d != keel::floor(d)) {
        throw Error("Dimension argument must be a positive integer scalar.",
                    0, 0, fn, "", "numkit:str:badDim");
    }
    return keel::as<keel::usize>(d);
}

keel::StringRef getJoinElem(const Value &arr, keel::usize i, bool &isMiss)
{
    if (arr.isString()) {
        if (strings::isMissing(arr, i)) {
            isMiss = true;
            return {};
        }
        return strings::elemRef(arr, i);
    }
    if (arr.isCell()) {
        const Value &c = cells::at(arr, i);
        if (c.isString() && strings::isMissing(c, 0u)) {
            isMiss = true;
            return {};
        }
        return c.asStringRef();
    }
    return arr.asStringRef();
}

Value splitRegexImpl(keel::StringRef s, const Value &delimArg, bool hasDelimArg,
                     bool collapse, bool asString, keel::Allocator *mr,
                     Value *matchesOut)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto *salloc = scratch.allocator();
    keel::String pat(salloc);
    if (!hasDelimArg) {
        pat.assign("\\s+");
    } else if (delimArg.isCell() || (delimArg.isString() && delimArg.numel() > 1u)) {
        for (keel::usize i = 0u; i < delimArg.numel(); ++i) {
            if (i > 0u) {
                pat.push_back('|');
            }
            const keel::StringRef sub = delimArg.isCell()
                ? cells::at(delimArg, i).asStringRef()
                : strings::elemRef(delimArg, i);
            pat.append("(?:");
            pat.append(sub);
            pat.push_back(')');
        }
    } else {
        pat.append(delimArg.asStringRef());
    }

    auto compiled = keel::regex::Regex::compile(
        pat.as_ref(), keel::regex::RegexOptions{.no_empty_match = true}, salloc);
    if (!compiled) {
        throw Error("strsplit: invalid regular expression delimiter.",
                    0, 0, "strsplit", "", "numkit:strsplit:badRegex");
    }
    const keel::Array<keel::regex::RegexMatch> hits = compiled->find_all(s, salloc);
    keel::Array<keel::StringRef> parts(salloc);
    keel::Array<keel::StringRef> matched(salloc);

    keel::usize cursor = 0u;
    keel::usize hi = 0u;
    while (hi < hits.size()) {
        const keel::usize mStart = hits[hi].full.start;
        keel::usize mEnd = hits[hi].full.end;
        parts.push_back(s.substr(cursor, mStart - cursor));
        if (collapse) {
            while (hi + 1u < hits.size() && hits[hi + 1u].full.start == mEnd) {
                ++hi;
                mEnd = hits[hi].full.end;
            }
        }
        matched.push_back(s.substr(mStart, mEnd - mStart));
        cursor = mEnd;
        ++hi;
    }
    parts.push_back(s.substr(cursor, s.size() - cursor));

    auto packTextVec = [&](keel::ArrayRef<keel::StringRef> vec) -> Value {
        if (asString) {
            Value out = strings::array(1u, vec.size(), mr);
            for (keel::usize k = 0u; k < vec.size(); ++k) {
                strings::elemSet(out, k, vec[k]);
            }
            return out;
        }
        Value out = cells::create(1u, vec.size(), mr);
        for (keel::usize k = 0u; k < vec.size(); ++k) {
            cells::atMut(out, k) = makeCharPart(vec[k], mr);
        }
        return out;
    };

    if (matchesOut != nullptr) {
        *matchesOut = packTextVec(matched.as_ref());
    }
    return packTextVec(parts.as_ref());
}

} // namespace

Value strjoin(const Value &c, const Value &delim, keel::Allocator *mr)
{
    if (!c.isCell() && !c.isString()) {
        throw Error("strjoin: first argument must be a cell array or string array",
                    0, 0, "strjoin", "", "numkit:strjoin:notCell");
    }
    const bool outString = c.isString();
    const keel::usize n = c.numel();
    keel::String out;
    bool outMiss = false;

    if (delim.isCell() || (delim.isString() && delim.numel() > 1u)) {
        const keel::usize nd = delim.numel();
        if (n > 0u && nd != n - 1u) {
            throw Error("strjoin: delimiter array must have one fewer "
                        "element than the first argument",
                        0, 0, "strjoin", "", "numkit:strjoin:badDelimCount");
        }
        for (keel::usize i = 0u; i < n; ++i) {
            if (i > 0u) {
                out.append(getJoinElem(delim, i - 1u, outMiss));
            }
            out.append(getJoinElem(c, i, outMiss));
        }
    } else {
        const bool defaultSep = delim.isUnset() || (!delim.isText() && delim.isEmpty());
        const keel::StringRef sep = defaultSep ? keel::StringRef(" ") : delim.asStringRef();
        for (keel::usize i = 0u; i < n; ++i) {
            if (i > 0u) {
                out.append(sep);
            }
            out.append(getJoinElem(c, i, outMiss));
        }
    }

    if (outString) {
        return outMiss ? strings::missing(mr) : strings::scalar(out.as_ref(), mr);
    }
    return makeCharPart(out.as_ref(), mr);
}

Value strjoin(const Value &c, keel::StringRef delim, keel::Allocator *mr)
{
    return strjoin(c, Value::fromString(delim, mr), mr);
}

Value join(const Value &arr, const Value &delim, const Value &dim, keel::Allocator *mr)
{
    if (!arr.isString() && !arr.isCell()) {
        throw Error("join: first argument must be a string or cell array",
                    0, 0, "join", "", "numkit:join:type");
    }
    const bool delimAsDim = dim.isUnset() && !delim.isUnset() &&
                            (delim.isNumeric() || delim.isLogical());
    const bool delimMissing = delimAsDim || delim.isUnset() ||
                              (!delim.isText() && delim.isEmpty());
    const keel::StringRef d = delimMissing ? keel::StringRef(" ") : delim.asStringRef();
    const Value &dimArg = delimAsDim ? delim : dim;
    const Dims &sd = arr.dims();
    const keel::i32 nd = sd.ndim();

    keel::usize dim1 = 0u;
    if (!dimArg.isUnset()) {
        dim1 = parsePositiveDim(dimArg, "join");
    } else {
        dim1 = keel::as<keel::usize>(nd);
        while (dim1 > 1u && sd.dim(keel::as<keel::i32>(dim1 - 1u)) == 1u) {
            --dim1;
        }
        if (arr.isScalar()) {
            dim1 = 2u;
        }
    }

    const keel::i32 ax = keel::as<keel::i32>(dim1 - 1u);
    keel::usize inner = 1u;
    for (keel::i32 i = 0; i < keel::min(ax, nd); ++i) {
        inner *= sd.dim(i);
    }
    const keel::usize len = (ax < nd) ? sd.dim(ax) : 1u;
    keel::usize outer = 1u;
    for (keel::i32 i = ax + 1; i < nd; ++i) {
        outer *= sd.dim(i);
    }

    keel::usize outD[Dims::kMaxRank];
    for (keel::i32 i = 0; i < nd; ++i) {
        outD[i] = sd.dim(i);
    }
    if (ax < nd) {
        outD[ax] = 1u;
    }
    keel::i32 outNd = nd;
    while (outNd > 2 && outD[outNd - 1] == 1u) {
        --outNd;
    }

    Value out = arr.isString()
        ? strings::arrayND(outD, outNd, mr)
        : cells::createND(outD, outNd, mr);

    for (keel::usize o = 0u; o < outer; ++o) {
        for (keel::usize in = 0u; in < inner; ++in) {
            keel::String acc;
            bool isMiss = false;
            for (keel::usize k = 0u; k < len; ++k) {
                if (k > 0u) {
                    acc.append(d);
                }
                const keel::usize srcIdx = (o * len + k) * inner + in;
                acc.append(getJoinElem(arr, srcIdx, isMiss));
                if (isMiss) {
                    break;
                }
            }
            const keel::usize dstIdx = o * inner + in;
            if (arr.isString()) {
                if (isMiss) {
                    strings::setMissing(out, dstIdx);
                } else {
                    strings::elemSet(out, dstIdx, acc.as_ref());
                }
            } else {
                cells::atMut(out, dstIdx) = makeCharPart(acc.as_ref(), mr);
            }
        }
    }
    return out;
}

Value join(const Value &arr, const Value &delimOrDim, keel::Allocator *mr)
{
    if (!delimOrDim.isUnset() && (delimOrDim.isNumeric() || delimOrDim.isLogical())) {
        return join(arr, Value::Empty, delimOrDim, mr);
    }
    return join(arr, delimOrDim, Value{}, mr);
}

Value strsplit(const Value &s, keel::StringRef delim, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> delims(scratch.allocator());
    delims.push_back(keel::String::from(delim, scratch.allocator()));
    return detail::strsplitImpl(s.asStringRef(), delims.as_ref(), true, mr);
}

Value strsplit(const Value &s, const Value &delim, keel::Allocator *mr)
{
    Value arg = delim;
    Value out;
    strsplit(s, keel::ArrayRef<Value>(&arg, 1u), keel::MutArrayRef<Value>(&out, 1u), mr);
    return out;
}

void strsplit(const Value &s, keel::ArrayRef<Value> opts,
              keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    bool collapse = true;
    bool isRegex = false;
    keel::usize optStart = 0u;
    bool hasDelimArg = false;

    if (!opts.empty()) {
        if ((opts.size() % 2u) == 1u) {
            hasDelimArg = true;
            optStart = 1u;
        } else {
            const keel::StringRef firstKey = opts[0].isText()
                ? opts[0].asStringRef()
                : keel::StringRef();
            if (firstKey.equals_ignore_ascii_case("CollapseDelimiters") ||
                firstKey.equals_ignore_ascii_case("DelimiterType")) {
                optStart = 0u;
            } else {
                hasDelimArg = true;
                optStart = 1u;
            }
        }
    }

    const keel::StringRef kNames[] = {"CollapseDelimiters", "DelimiterType"};
    argcheck::forEachNvPair(opts, optStart,
                            keel::ArrayRef<keel::StringRef>(kNames, 2u),
                            "strsplit", "unknownOption",
                            [&](keel::usize hit, const Value &val) {
                                if (hit == 0u) {
                                    collapse = val.toBool();
                                } else {
                                    const keel::StringRef dt = val.asStringRef();
                                    if (dt.equals_ignore_ascii_case("Simple")) {
                                        isRegex = false;
                                    } else if (dt.equals_ignore_ascii_case("RegularExpression")) {
                                        isRegex = true;
                                    } else {
                                        throw Error("strsplit: DelimiterType must be 'Simple' or 'RegularExpression'",
                                                    0, 0, "strsplit", "", "numkit:strsplit:badDelimType");
                                    }
                                }
                            });

    const bool asString = s.isString();
    if (isRegex) {
        Value matches;
        Value *matchPtr = (outs.size() >= 2u) ? &matches : nullptr;
        Value res = splitRegexImpl(s.asStringRef(), hasDelimArg ? opts[0] : Value::Empty,
                                   hasDelimArg, collapse, asString, mr, matchPtr);
        if (!outs.empty()) {
            outs[0] = keel::move(res);
        }
        if (outs.size() >= 2u) {
            outs[1] = keel::move(matches);
        }
        return;
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> delims(scratch.allocator());
    if (hasDelimArg) {
        detail::appendDelims(opts[0], delims);
    } else {
        detail::appendDefaultWhitespace(delims);
    }

    keel::Array<keel::String> matched(scratch.allocator());
    keel::Array<keel::String> *mPtr = (outs.size() >= 2u) ? &matched : nullptr;
    Value c = detail::strsplitImpl(s.asStringRef(), delims.as_ref(), collapse, mr, mPtr);
    if (asString) {
        Value strOut = strings::array(1u, c.numel(), mr);
        for (keel::usize k = 0u; k < c.numel(); ++k) {
            strings::elemSet(strOut, k, cells::at(c, k).asStringRef());
        }
        c = keel::move(strOut);
    } else {
        for (keel::usize k = 0u; k < c.numel(); ++k) {
            if (cells::at(c, k).asStringRef().empty()) {
                cells::atMut(c, k) = Value::matrix(0u, 0u, ValueType::CHAR, mr);
            }
        }
    }
    if (!outs.empty()) {
        outs[0] = keel::move(c);
    }
    if (outs.size() >= 2u) {
        if (asString) {
            Value mc = strings::array(1u, matched.size(), mr);
            for (keel::usize k = 0u; k < matched.size(); ++k) {
                strings::elemSet(mc, k, matched[k]);
            }
            outs[1] = keel::move(mc);
        } else {
            Value mc = cells::create(1u, matched.size(), mr);
            for (keel::usize k = 0u; k < matched.size(); ++k) {
                cells::atMut(mc, k) = makeCharPart(matched[k].as_ref(), mr);
            }
            outs[1] = keel::move(mc);
        }
    }
}

Value split(const Value &s, const Value &delim, const Value &dim, keel::Allocator *mr)
{
    const bool noDelim = delim.isUnset() || (!delim.isText() && delim.isEmpty());
    const keel::StringRef dRef = noDelim ? keel::StringRef(" ") : delim.asStringRef();
    const bool hasDim = !dim.isUnset();
    const keel::usize explicitDim = hasDim ? parsePositiveDim(dim, "split") : 0u;
    keel::ArenaTemp scratch = keel::get_scratch(mr);

    if (s.isString() && s.numel() > 1u) {
        const keel::usize n = s.numel();
        keel::Array<keel::Array<keel::StringRef>> elemParts(scratch.allocator());
        elemParts.reserve(n);
        keel::usize expectedK = keel::kInvalidIndex;
        for (keel::usize i = 0u; i < n; ++i) {
            keel::Array<keel::StringRef> p(scratch.allocator());
            if (!strings::isMissing(s, i)) {
                splitKeepEmpty(strings::elemRef(s, i), dRef, p);
                if (expectedK == keel::kInvalidIndex) {
                    expectedK = p.size();
                } else if (p.size() != expectedK) {
                    throw Error("Size of split dimension must match across elements",
                                0, 0, "split", "", "nk:split:sizeMismatch");
                }
            }
            elemParts.push_back(keel::move(p));
        }
        const keel::usize k = (expectedK == keel::kInvalidIndex) ? 1u : expectedK;
        const Dims &sd = s.dims();
        const keel::i32 nd = sd.ndim();
        keel::usize outD[Dims::kMaxRank];
        keel::i32 outNd = 0;
        keel::usize inner = 1u;

        if (!hasDim) {
            if (nd == 2 && sd.cols() == 1u) {
                outD[0] = sd.rows();
                outD[1] = k;
                outNd = 2;
                inner = sd.rows();
            } else {
                for (keel::i32 d = 0; d < nd; ++d) outD[d] = sd.dim(d);
                outD[nd] = k;
                outNd = nd + 1;
                inner = n;
            }
        } else {
            const keel::i32 ax = keel::as<keel::i32>(explicitDim - 1u);
            if (ax >= nd) {
                for (keel::i32 d = 0; d < nd; ++d) outD[d] = sd.dim(d);
                for (keel::i32 d = nd; d < ax; ++d) outD[d] = 1u;
                outD[ax] = k;
                outNd = ax + 1;
                inner = n;
            } else if (ax == nd - 1 && sd.dim(ax) == 1u) {
                for (keel::i32 d = 0; d < nd; ++d) outD[d] = sd.dim(d);
                outD[ax] = k;
                outNd = nd;
                for (keel::i32 d = 0; d < ax; ++d) inner *= sd.dim(d);
            } else {
                for (keel::i32 d = 0; d < ax; ++d) {
                    outD[d] = sd.dim(d);
                    inner *= sd.dim(d);
                }
                outD[ax] = k;
                for (keel::i32 d = ax; d < nd; ++d) {
                    outD[d + 1] = sd.dim(d);
                }
                outNd = nd + 1;
            }
        }

        Value r = strings::arrayND(outD, outNd, mr);
        for (keel::usize i = 0u; i < n; ++i) {
            const keel::usize o = i / inner;
            const keel::usize in = i % inner;
            for (keel::usize j = 0u; j < k; ++j) {
                const keel::usize dst = (o * k + j) * inner + in;
                if (strings::isMissing(s, i)) {
                    strings::setMissing(r, dst);
                } else {
                    strings::elemSet(r, dst, elemParts[i][j]);
                }
            }
        }
        return r;
    }

    if (s.isString() && strings::isMissing(s, 0u)) {
        return strings::missing(mr);
    }

    const keel::StringRef sRef = s.asStringRef();
    keel::Array<keel::StringRef> parts(scratch.allocator());
    splitKeepEmpty(sRef, dRef, parts);
    const keel::usize rows = (hasDim && explicitDim == 2u) ? 1u : parts.size();
    const keel::usize cols = (hasDim && explicitDim == 2u) ? parts.size() : 1u;

    if (s.isString()) {
        Value r = strings::array(rows, cols, mr);
        for (keel::usize i = 0u; i < parts.size(); ++i) {
            strings::elemSet(r, i, parts[i]);
        }
        return r;
    }

    Value c = cells::create(rows, cols, mr);
    for (keel::usize i = 0u; i < parts.size(); ++i) {
        cells::atMut(c, i) = makeCharPart(parts[i], mr);
    }
    return c;
}

Value split(const Value &s, const Value &delim, keel::Allocator *mr)
{
    return split(s, delim, Value{}, mr);
}

Value splitlines(const Value &s, keel::Allocator *mr)
{
    if (!s.isText()) {
        throw Error("splitlines: input must be a character vector or string",
                    0, 0, "splitlines", "", "numkit:splitlines:type");
    }
    if (s.isString() && strings::isMissing(s, 0u)) {
        return strings::missing(mr);
    }
    const keel::StringRef ss = s.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto *salloc = scratch.allocator();
    keel::Array<keel::StringRef> parts(salloc);
    keel::usize lineStart = 0u;
    keel::usize i = 0u;
    while (i < ss.size()) {
        if (ss[i] == '\r') {
            parts.push_back(ss.substr(lineStart, i - lineStart));
            if (i + 1u < ss.size() && ss[i + 1u] == '\n') {
                ++i;
            }
            lineStart = i + 1u;
        } else if (ss[i] == '\n') {
            parts.push_back(ss.substr(lineStart, i - lineStart));
            lineStart = i + 1u;
        }
        ++i;
    }
    parts.push_back(ss.substr(lineStart, ss.size() - lineStart));

    if (s.isString()) {
        Value out = strings::array(parts.size(), 1u, mr);
        for (keel::usize k = 0u; k < parts.size(); ++k) {
            strings::elemSet(out, k, parts[k]);
        }
        return out;
    }
    auto out = cells::create(parts.size(), 1u, mr);
    for (keel::usize k = 0u; k < parts.size(); ++k) {
        cells::atMut(out, k) = makeCharPart(parts[k], mr);
    }
    return out;
}

} // namespace numkit::str
