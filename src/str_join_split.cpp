// src/str_join_split.cpp
//
// String concatenation, joining, splitting, tokenization, and text construction.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/dims_args.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>

namespace numkit::str {

namespace {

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

} // namespace

Value strcat(keel::ArrayRef<Value> parts, keel::Allocator *mr)
{
    bool anyCell = false;
    bool anyNonScalarStr = false;
    keel::usize targetRows = 1u;
    keel::usize targetCols = 1u;
    keel::for_each(parts, [&](const Value &p) {
        if (p.isCell()) {
            anyCell = true;
            if (p.numel() != 1u) {
                targetRows = p.dims().rows();
                targetCols = p.dims().cols();
            }
        } else if (p.isString() && p.numel() != 1u) {
            anyNonScalarStr = true;
            targetRows = p.dims().rows();
            targetCols = p.dims().cols();
        }
    });
    if (anyCell) {
        Value out = Value::cell(targetRows, targetCols, mr);
        const keel::usize n = targetRows * targetCols;
        for (keel::usize i = 0u; i < n; ++i) {
            keel::String s;
            keel::for_each(parts, [&](const Value &p) {
                if (p.isCell()) {
                    if (p.numel() == 1u) {
                        s.append(p.cellAt(0u).asStringRef());
                    } else if (i < p.numel()) {
                        s.append(p.cellAt(i).asStringRef());
                    }
                } else if (p.isString() && p.numel() != 1u) {
                    if (i < p.numel()) {
                        s.append(p.stringElemRef(i));
                    }
                } else {
                    s.append(p.asStringRef());
                }
            });
            out.cellAt(i) = Value::fromString(s, mr);
        }
        return out;
    }
    if (anyNonScalarStr) {
        Value out = Value::stringArray(targetRows, targetCols, mr);
        const keel::usize n = targetRows * targetCols;
        for (keel::usize i = 0u; i < n; ++i) {
            keel::String s;
            keel::for_each(parts, [&](const Value &p) {
                if (p.isString() && p.numel() != 1u) {
                    if (i < p.numel()) {
                        s.append(p.stringElemRef(i));
                    }
                } else {
                    s.append(p.asStringRef());
                }
            });
            out.stringElemSet(i, s);
        }
        return out;
    }
    keel::String result;
    keel::for_each(parts, [&](const Value &p) {
        result.append(p.asStringRef());
    });
    return Value::fromString(result, mr);
}

Value append(keel::ArrayRef<Value> parts, keel::Allocator *mr)
{
    keel::String out;
    keel::for_each(parts, [&](const Value &p) {
        out.append(p.asStringRef());
    });
    return Value::fromString(out, mr);
}

Value strjoin(const Value &c, const Value &delim, keel::Allocator *mr)
{
    if (!c.isCell()) {
        throw Error("strjoin: first argument must be a cell array",
                    0, 0, "strjoin", "", "numkit:strjoin:notCell");
    }
    const keel::usize n = c.numel();
    keel::String out;
    if (delim.isCell()) {
        const keel::usize nd = delim.numel();
        if (n > 0u && nd != n - 1u) {
            throw Error("strjoin: delimiter cell array must have one fewer "
                        "element than the first argument",
                        0, 0, "strjoin", "", "numkit:strjoin:badDelimCount");
        }
        for (keel::usize i = 0u; i < n; ++i) {
            if (i > 0u) {
                out.append(delim.cellAt(i - 1u).asStringRef());
            }
            out.append(c.cellAt(i).asStringRef());
        }
    } else {
        const keel::StringRef sep =
            delim.isEmpty() ? keel::StringRef(" ") : delim.asStringRef();
        for (keel::usize i = 0u; i < n; ++i) {
            if (i > 0u) {
                out.append(sep);
            }
            out.append(c.cellAt(i).asStringRef());
        }
    }
    return Value::fromString(out, mr);
}

Value strjoin(const Value &c, keel::StringRef delim, keel::Allocator *mr)
{
    return strjoin(c, Value::fromString(delim, mr), mr);
}

Value join(const Value &arr, const Value &delim, keel::Allocator *mr)
{
    const keel::StringRef d = delim.isEmpty() ? keel::StringRef(" ") : delim.asStringRef();
    auto appendElem = [&](keel::String &dst, keel::usize i) {
        if (arr.isString()) {
            dst.append(arr.stringElemRef(i));
        } else if (arr.isCell()) {
            dst.append(arr.cellAt(i).asStringRef());
        } else {
            dst.append(arr.asStringRef());
        }
    };

    if (arr.isScalar()) {
        keel::String s;
        appendElem(s, 0u);
        return Value::stringScalar(s, mr);
    }

    const auto &dims = arr.dims();
    const keel::usize rows = dims.rows();
    const keel::usize cols = dims.cols();

    if (rows == 1u || cols == 1u) {
        keel::String out;
        for (keel::usize i = 0u; i < arr.numel(); ++i) {
            if (i > 0u) {
                out.append(d);
            }
            appendElem(out, i);
        }
        return Value::stringScalar(out, mr);
    }

    Value r = Value::stringArray(rows, 1u, mr);
    for (keel::usize row = 0u; row < rows; ++row) {
        keel::String out;
        for (keel::usize col = 0u; col < cols; ++col) {
            if (col > 0u) {
                out.append(d);
            }
            appendElem(out, col * rows + row);
        }
        r.stringElemSet(row, out);
    }
    return r;
}

Value join(const Value &arr, const Value &delim, const Value &dim, keel::Allocator *mr)
{
    keel::unused(dim);
    return join(arr, delim.isUnset() ? Value::Empty : delim, mr);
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
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> delims(scratch.allocator());
    detail::appendDelims(delim, delims);
    return detail::strsplitImpl(s.asStringRef(), delims.as_ref(), true, mr);
}

void strsplit(const Value &s, keel::ArrayRef<Value> opts,
              keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> delims(scratch.allocator());
    bool collapse = true;
    keel::usize optStart = 0u;
    if (!opts.empty()) {
        detail::appendDelims(opts[0], delims);
        optStart = 1u;
    } else {
        detail::appendDefaultWhitespace(delims);
    }
    const keel::usize nPairs = (opts.size() > optStart) ? (opts.size() - optStart) / 2u : 0u;
    for (keel::usize pIdx = 0u; pIdx < nPairs; ++pIdx) {
        const keel::usize k = optStart + pIdx * 2u;
        keel::String name = opts[k].toString();
        name.to_ascii_lower_in_place();
        if (name == "collapsedelimiters") {
            collapse = !opts[k + 1u].isEmpty() && opts[k + 1u].toScalar() != 0.0;
        }
    }
    if (outs.size() >= 2u) {
        keel::Array<keel::String> matched(scratch.allocator());
        outs[0] = detail::strsplitImpl(s.toString(), delims.as_ref(), collapse, mr, &matched);
        auto mc = Value::cell(1u, matched.size(), mr);
        for (keel::usize k = 0u; k < matched.size(); ++k) {
            mc.cellAt(k) = Value::fromString(matched[k], mr);
        }
        outs[1] = mc;
    } else if (!outs.empty()) {
        outs[0] = detail::strsplitImpl(s.toString(), delims.as_ref(), collapse, mr);
    }
}

Value split(const Value &s, const Value &delim, keel::Allocator *mr)
{
    const keel::StringRef dRef = delim.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);

    if (s.isString() && s.numel() > 1u) {
        const keel::usize n = s.numel();
        keel::Array<keel::Array<keel::StringRef>> elemParts(scratch.allocator());
        elemParts.reserve(n);
        keel::usize expectedK = keel::kInvalidIndex;
        for (keel::usize i = 0u; i < n; ++i) {
            keel::Array<keel::StringRef> p(scratch.allocator());
            if (!s.stringIsMissing(i)) {
                splitKeepEmpty(s.stringElemRef(i), dRef, p);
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
        Value r;
        if (sd.ndim() == 2 && sd.cols() == 1u) {
            r = Value::stringArray(sd.rows(), k, mr);
        } else {
            const keel::i32 nd = sd.ndim();
            keel::usize outD[Dims::kMaxRank];
            for (keel::i32 d = 0; d < nd; ++d) outD[d] = sd.dim(d);
            outD[nd] = k;
            r = Value::stringArrayND(outD, nd + 1, mr);
        }
        for (keel::usize i = 0u; i < n; ++i) {
            for (keel::usize j = 0u; j < k; ++j) {
                if (s.stringIsMissing(i))
                    r.stringSetMissing(j * n + i);
                else
                    r.stringElemSet(j * n + i, elemParts[i][j]);
            }
        }
        return r;
    }

    if (s.isString() && s.stringIsMissing(0u))
        return Value::stringMissing(mr);

    const keel::StringRef sRef = s.asStringRef();
    keel::Array<keel::StringRef> parts(scratch.allocator());
    splitKeepEmpty(sRef, dRef, parts);

    if (s.isString()) {
        Value r = Value::stringArray(parts.size(), 1u, mr);
        for (keel::usize i = 0u; i < parts.size(); ++i) {
            r.stringElemSet(i, parts[i]);
        }
        return r;
    }

    Value c = Value::cell(parts.size(), 1u, mr);
    for (keel::usize i = 0u; i < parts.size(); ++i) {
        c.cellAt(i) = Value::fromString(parts[i], mr);
    }
    return c;
}

Value split(const Value &s, const Value &delim, const Value &dim, keel::Allocator *mr)
{
    keel::unused(dim);
    if (delim.isUnset()) {
        Value sp = Value::fromString(" ", mr);
        return split(s, sp, mr);
    }
    return split(s, delim, mr);
}

Value splitlines(const Value &s, keel::Allocator *mr)
{
    const keel::StringRef ss = s.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto *salloc = scratch.allocator();
    keel::Array<keel::String> parts(salloc);
    keel::String cur(salloc);
    keel::usize i = 0u;
    while (i < ss.size()) {
        const char c = ss[i];
        if (c == '\r') {
            parts.push_back(keel::move(cur));
            cur = keel::String(salloc);
            if (i + 1u < ss.size() && ss[i + 1u] == '\n') {
                ++i;
            }
        } else if (c == '\n') {
            parts.push_back(keel::move(cur));
            cur = keel::String(salloc);
        } else {
            cur.push_back(c);
        }
        ++i;
    }
    parts.push_back(keel::move(cur));
    auto out = Value::cell(parts.size(), 1u, mr);
    for (keel::usize k = 0u; k < parts.size(); ++k) {
        out.cellAt(k) = Value::fromString(parts[k], mr);
    }
    return out;
}

void strtok(const Value &str, const Value &delimVal,
            keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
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

    if (!outs.empty()) {
        outs[0] = Value::fromString(s.substr(start, end - start), mr);
    }
    if (outs.size() >= 2u) {
        outs[1] = Value::fromString(
            end < s.size() ? s.substr(end, s.size() - end) : keel::StringRef("", 0u),
            mr);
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
        return Value::stringScalar("", mr);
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
    auto v = (p == 0u) ? Value::stringArray(r, c, mr)
                       : Value::stringArray3D(r, c, p, mr);
    for (keel::usize i = 0u; i < v.numel(); ++i) {
        v.stringElemSet(i, "");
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
