// src/str_edit.cpp
//
// Text case transforms, whitespace trimming, padding, justification, reverse, and length.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>

namespace numkit::str {

namespace {

keel::String readSide(const Value &side, const char *def)
{
    if (side.isEmpty()) {
        return keel::String::from(def);
    }
    if (!side.isText()) {
        throw numkit::Error("string-side argument must be a string");
    }
    keel::String s = side.toString();
    s.to_ascii_lower_in_place();
    return s;
}

keel::usize defaultPadWidth(const Value &s)
{
    keel::usize mx = 0u;
    if (s.isCell()) {
        detail::forEachIndex(s.numel(), [&](keel::usize i) {
            mx = keel::max(mx, s.cellAt(i).toString().size());
        });
        return mx;
    }
    if (s.isString()) {
        detail::forEachIndex(s.numel(), [&](keel::usize i) {
            mx = keel::max(mx, s.stringElem(i).size());
        });
        return mx;
    }
    return s.toString().size();
}

keel::String padOne(keel::StringRef r, keel::usize n, keel::StringRef sd, char ch)
{
    if (r.size() >= n) {
        return keel::String::from(r);
    }
    const keel::usize padLen = n - r.size();
    keel::String out;
    out.reserve(n);
    if (sd == "left") {
        out.resize(padLen, ch);
        out.append(r);
    } else if (sd == "both") {
        const keel::usize left = padLen / 2u;
        out.resize(left, ch);
        out.append(r);
        detail::forEachIndex(padLen - left, [&](keel::usize) { out.push_back(ch); });
    } else {
        out.append(r);
        detail::forEachIndex(padLen, [&](keel::usize) { out.push_back(ch); });
    }
    return out;
}

} // namespace

Value upper(const Value &s, keel::Allocator *mr)
{
    auto op = [](keel::StringRef r) -> keel::String {
        keel::String out = keel::String::from(r);
        out.to_ascii_upper_in_place();
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value lower(const Value &s, keel::Allocator *mr)
{
    auto op = [](keel::StringRef r) -> keel::String {
        keel::String out = keel::String::from(r);
        out.to_ascii_lower_in_place();
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value strtrim(const Value &s, keel::Allocator *mr)
{
    auto op = [](keel::StringRef r) -> keel::String {
        auto isTrimWs = [](char c) {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n';
        };
        keel::usize start = 0u;
        detail::whileLoop([&]() { return start < r.size() && isTrimWs(r[start]); },
                          [&]() { ++start; });
        if (start == r.size()) {
            return keel::String();
        }
        keel::usize end = r.size() - 1u;
        detail::whileLoop([&]() { return end > start && isTrimWs(r[end]); },
                          [&]() { --end; });
        return keel::String::from(r.substr(start, end - start + 1u));
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value deblank(const Value &s, keel::Allocator *mr)
{
    auto op = [](keel::StringRef r) -> keel::String {
        auto isDeblankWs = [](char c) {
            return c == '\0' || c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
        };
        keel::usize len = r.size();
        detail::whileLoop([&]() { return len > 0u && isDeblankWs(r[len - 1u]); },
                          [&]() { --len; });
        return keel::String::from(r.substr(0u, len));
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value strip(const Value &s, keel::Allocator *mr)
{
    return strip(s, Value::Empty, Value::Empty, mr);
}

Value strip(const Value &s, const Value &side, const Value &ch, keel::Allocator *mr)
{
    const keel::String sd = readSide(side, "both");
    const keel::StringRef sdRef = sd.as_ref();
    keel::StringRef csRef(" \t\r\n\f\v");
    bool noStrip = false;
    if (!ch.isEmpty() && ch.isText()) {
        csRef = ch.asStringRef();
        if (csRef.empty()) {
            noStrip = true;
        }
    }
    auto stripOne = [&](keel::StringRef r) -> keel::String {
        if (noStrip) {
            return keel::String::from(r);
        }
        keel::usize beg = 0u;
        keel::usize end = r.size();
        if (sdRef == "left" || sdRef == "both") {
            detail::whileLoop([&]() { return beg < end && csRef.find(r[beg]) != keel::kInvalidIndex; },
                              [&]() { ++beg; });
        }
        if (sdRef == "right" || sdRef == "both") {
            detail::whileLoop([&]() { return end > beg && csRef.find(r[end - 1u]) != keel::kInvalidIndex; },
                              [&]() { --end; });
        }
        return keel::String::from(r.substr(beg, end - beg));
    };
    return detail::mapStringPreserveClass(s, stripOne, mr);
}

Value pad(const Value &s, keel::usize n, const Value &side, const Value &padChar, keel::Allocator *mr)
{
    const keel::String sd = readSide(side, "right");
    const keel::StringRef sdRef = sd.as_ref();
    if (sdRef != "left" && sdRef != "right" && sdRef != "both") {
        throw Error("pad: side must be 'left', 'right', or 'both'",
                    0, 0, "pad", "", "numkit:pad:badSide");
    }
    char ch = ' ';
    if (!padChar.isEmpty() && padChar.isText()) {
        const keel::StringRef p = padChar.asStringRef();
        if (!p.empty()) {
            ch = p[0];
        }
    }
    auto op = [&](keel::StringRef r) { return padOne(r, n, sdRef, ch); };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value pad(const Value &s, const Value &opt1, const Value &opt2, const Value &opt3, keel::Allocator *mr)
{
    const bool haveN = !opt1.isEmpty() && !opt1.isText();
    const keel::usize n = haveN ? argcheck::arrayDim(opt1, "pad") : defaultPadWidth(s);
    const Value &sideRef = haveN ? opt2 : opt1;
    const Value &chRef = haveN ? opt3 : opt2;
    return pad(s, n, sideRef.isEmpty() ? Value::Empty : sideRef,
               chRef.isEmpty() ? Value::Empty : chRef, mr);
}

Value strjust(const Value &M, keel::StringRef side, keel::Allocator *mr)
{
    if (!M.isChar()) {
        throw Error("strjust: input must be a char matrix",
                    0, 0, "strjust", "", "numkit:strjust:badInput");
    }
    const auto &dims = M.dims();
    const keel::usize rows = dims.rows();
    const keel::usize cols = dims.cols();
    const keel::StringRef src = M.asStringRef();
    if (rows == 0u || cols == 0u) {
        return M;
    }

    Value res = Value::matrix(rows, cols, ValueType::CHAR, mr);
    char *out = res.charDataMut();
    keel::mem_set(out, ' ', rows * cols);
    detail::forEachIndex(rows, [&](keel::usize r) {
        keel::usize firstNonSp = cols;
        keel::usize lastNonSp = 0u;
        bool hasNonSp = false;
        detail::forEachIndex(cols, [&](keel::usize c) {
            const char ch = src[c * rows + r];
            if (ch != ' ') {
                if (!hasNonSp) {
                    firstNonSp = c;
                    hasNonSp = true;
                }
                lastNonSp = c;
            }
        });
        if (!hasNonSp) {
            return;
        }
        const keel::usize len = lastNonSp - firstNonSp + 1u;
        keel::usize target = 0u;
        if (side == "left") target = 0u;
        else if (side == "center") target = (cols - len) / 2u;
        else if (side == "right") target = cols - len;
        else {
            throw Error("strjust: side must be 'left', 'right', or 'center'",
                        0, 0, "strjust", "", "numkit:strjust:badSide");
        }
        detail::forEachIndex(len, [&](keel::usize c) {
            out[(target + c) * rows + r] = src[(firstNonSp + c) * rows + r];
        });
    });
    return res;
}

Value strjust(const Value &M, const Value &sideVal, keel::Allocator *mr)
{
    keel::String side = keel::String::from("right");
    if (!sideVal.isUnset()) {
        if (!sideVal.isText()) {
            throw Error("strjust: side must be a char or string",
                        0, 0, "strjust", "", "numkit:strjust:badSide");
        }
        side = sideVal.toString();
    }
    return strjust(M, side.as_ref(), mr);
}

Value reverse(const Value &s, keel::Allocator *mr)
{
    auto op = [](keel::StringRef r) -> keel::String {
        keel::String out = keel::String::from(r);
        keel::reverse(out.begin(), out.end());
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value strlength(const Value &s, keel::Allocator *mr)
{
    if (s.isString()) {
        if (s.isScalar()) {
            return Value::scalar(keel::as<keel::f64>(s.asStringRef().size()), mr);
        }
        auto result = Value::like(s, ValueType::DOUBLE, mr);
        keel::f64 *rd = result.doubleDataMut();
        detail::forEachIndex(s.numel(), [&](keel::usize i) {
            rd[i] = keel::as<keel::f64>(s.stringElemRef(i).size());
        });
        return result;
    }
    if (s.isChar()) {
        return Value::scalar(keel::as<keel::f64>(s.numel()), mr);
    }
    throw Error("Input must be a string or char array", 0, 0, "strlength", "",
                "numkit:strlength:unsupportedType");
}

} // namespace numkit::str
