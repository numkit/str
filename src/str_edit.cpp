// src/str_edit.cpp
//
// Text case transforms, whitespace trimming, padding, justification, reverse, and length.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/utf8.h>
#include <keel/arena.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/datatypes.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str {

namespace {

keel::String readSide(const Value &side, keel::StringRef def)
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
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            mx = keel::max(mx, cells::at(s, i).toString().size());
        }
        return mx;
    }
    if (s.isString()) {
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            mx = keel::max(mx, strings::elem(s, i).size());
        }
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
        for (keel::usize k = 0u; k < padLen - left; ++k) {
            out.push_back(ch);
        }
    } else {
        out.append(r);
        for (keel::usize k = 0u; k < padLen; ++k) {
            out.push_back(ch);
        }
    }
    return out;
}

} // namespace

Value upper(const Value &s, keel::Allocator *mr)
{
    if (s.isNumeric() || s.isLogical())
        return s;
    if (s.isChar()) {
        if (s.isEmpty()) return s;
        Value out = Value::forDimsUninit(s.dims(), ValueType::CHAR, mr);
        const keel::ArrayRef<char> src = s.span<char>();
        char *dst = out.dataMut<char>();
        for (keel::usize i = 0u; i < s.numel(); ++i)
            dst[i] = keel::to_ascii_upper(src[i]);
        return out;
    }
    auto op = [](keel::StringRef r) -> keel::String {
        keel::String out = keel::String::from(r);
        out.to_ascii_upper_in_place();
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value lower(const Value &s, keel::Allocator *mr)
{
    if (s.isNumeric() || s.isLogical())
        return s;
    if (s.isChar()) {
        if (s.isEmpty()) return s;
        Value out = Value::forDimsUninit(s.dims(), ValueType::CHAR, mr);
        const keel::ArrayRef<char> src = s.span<char>();
        char *dst = out.dataMut<char>();
        for (keel::usize i = 0u; i < s.numel(); ++i)
            dst[i] = keel::to_ascii_lower(src[i]);
        return out;
    }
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
        while (start < r.size() && isTrimWs(r[start])) {
            ++start;
        }
        if (start == r.size()) {
            return keel::String();
        }
        keel::usize end = r.size() - 1u;
        while (end > start && isTrimWs(r[end])) {
            --end;
        }
        return keel::String::from(r.substr(start, end - start + 1u));
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value deblank(const Value &s, keel::Allocator *mr)
{
    auto isDeblankWs = [](char c) {
        return c == '\0' || c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
    };
    if (s.isNumeric() || s.isLogical())
        return s;
    if (s.isChar() && s.dims().rows() > 1u) {
        const keel::usize nr = s.dims().rows();
        const keel::usize nc = s.dims().cols();
        const keel::ArrayRef<char> src = s.span<char>();
        keel::usize keepCols = nc;
        while (keepCols > 0u) {
            bool allBlank = true;
            for (keel::usize r = 0u; r < nr; ++r) {
                if (!isDeblankWs(src[(keepCols - 1u) * nr + r])) {
                    allBlank = false;
                    break;
                }
            }
            if (!allBlank) break;
            --keepCols;
        }
        Value out = Value::matrix(nr, keepCols, ValueType::CHAR, mr);
        if (keepCols > 0u)
            keel::mem_copy(out.dataMut<char>(), src.data(), nr * keepCols);
        return out;
    }
    auto op = [&](keel::StringRef r) -> keel::String {
        keel::usize len = r.size();
        while (len > 0u && isDeblankWs(r[len - 1u])) {
            --len;
        }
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
    if (sdRef != "left" && sdRef != "right" && sdRef != "both") {
        throw Error("strip: side must be 'left', 'right', or 'both'",
                    0, 0, "strip", "", "numkit:strip:badSide");
    }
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
            while (beg < end && csRef.find(r[beg]) != keel::kInvalidIndex) {
                ++beg;
            }
        }
        if (sdRef == "right" || sdRef == "both") {
            while (end > beg && csRef.find(r[end - 1u]) != keel::kInvalidIndex) {
                --end;
            }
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
    if (!padChar.isEmpty()) {
        if (!padChar.isText()) {
            throw Error("pad: pad character must be a single character",
                        0, 0, "pad", "", "numkit:pad:badPadChar");
        }
        const keel::String p = padChar.toString();
        if (p.size() != 1u) {
            throw Error("pad: pad character must be a single character",
                        0, 0, "pad", "", "numkit:pad:badPadChar");
        }
        ch = p[0];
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

namespace {

keel::i32 parseJustifySide(keel::StringRef side)
{
    if (side == "left") return 0;
    if (side == "center") return 1;
    if (side == "right") return 2;
    throw Error("strjust: side must be 'left', 'right', or 'center'",
                0, 0, "strjust", "", "numkit:strjust:badSide");
}

keel::String justifyLine(keel::StringRef src, keel::i32 sideCode, keel::Allocator *alloc)
{
    const keel::usize len = src.size();
    keel::String out(alloc);
    out.reserve(len);
    for (keel::usize i = 0u; i < len; ++i) out.push_back(' ');
    if (len == 0u) return out;
    keel::usize first = len, last = 0u;
    bool hasNonSp = false;
    for (keel::usize i = 0u; i < len; ++i) {
        if (src[i] != ' ') {
            if (!hasNonSp) { first = i; hasNonSp = true; }
            last = i;
        }
    }
    if (!hasNonSp) return out;
    const keel::usize core = last - first + 1u;
    const keel::usize target = (sideCode == 0) ? 0u : ((sideCode == 1) ? ((len - core) / 2u) : (len - core));
    for (keel::usize i = 0u; i < core; ++i) out[target + i] = src[first + i];
    return out;
}

} // namespace

Value strjust(const Value &M, keel::StringRef side, keel::Allocator *mr)
{
    const keel::i32 sideCode = parseJustifySide(side);
    if (M.isString()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        Value res = Value::like(M, ValueType::STRING, mr);
        for (keel::usize i = 0u; i < M.numel(); ++i) {
            if (strings::isMissing(M, i)) { strings::setMissing(res, i); continue; }
            strings::elemSet(res, i, justifyLine(strings::elemRef(M, i), sideCode, scratch.allocator()).as_ref());
        }
        return res;
    }
    if (M.isCell()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        Value res = Value::like(M, ValueType::CELL, mr);
        for (keel::usize i = 0u; i < M.numel(); ++i) {
            const Value &el = cells::at(M, i);
            if (!el.isChar())
                throw Error("strjust: cell elements must be character vectors",
                            0, 0, "strjust", "", "numkit:strjust:badInput");
            cells::atMut(res, i) = Value::fromString(
                justifyLine(el.asStringRef(), sideCode, scratch.allocator()).as_ref(), mr);
        }
        return res;
    }
    if (!M.isChar()) {
        throw Error("strjust: input must be text",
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
    char *out = res.dataMut<char>();
    keel::mem_set(out, ' ', rows * cols);
    for (keel::usize r = 0u; r < rows; ++r) {
        keel::usize firstNonSp = cols;
        keel::usize lastNonSp = 0u;
        bool hasNonSp = false;
        for (keel::usize c = 0u; c < cols; ++c) {
            const char ch = src[c * rows + r];
            if (ch != ' ') {
                if (!hasNonSp) {
                    firstNonSp = c;
                    hasNonSp = true;
                }
                lastNonSp = c;
            }
        }
        if (!hasNonSp) {
            continue;
        }
        const keel::usize len = lastNonSp - firstNonSp + 1u;
        const keel::usize target = (sideCode == 0) ? 0u : ((sideCode == 1) ? ((cols - len) / 2u) : (cols - len));
        for (keel::usize c = 0u; c < len; ++c) {
            out[(target + c) * rows + r] = src[(firstNonSp + c) * rows + r];
        }
    }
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
    auto textCharLen = [](keel::StringRef r) noexcept -> keel::f64 {
        return keel::as<keel::f64>(keel::utf8_validate(r) ? keel::utf8_codepoint_count(r) : r.size());
    };
    if (s.isString()) {
        if (s.isScalar()) {
            if (strings::isMissing(s, 0u))
                return Value::scalar(keel::Limits<keel::f64>::quiet_nan(), mr);
            return Value::scalar(textCharLen(strings::elemRef(s, 0u)), mr);
        }
        auto result = Value::like(s, ValueType::DOUBLE, mr);
        keel::f64 *rd = result.dataMut<keel::f64>();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            rd[i] = strings::isMissing(s, i)
                ? keel::Limits<keel::f64>::quiet_nan()
                : textCharLen(strings::elemRef(s, i));
        }
        return result;
    }
    if (s.isCell()) {
        auto result = Value::matrix(s.dims().rows(), s.dims().cols(), ValueType::DOUBLE, mr);
        keel::f64 *rd = result.dataMut<keel::f64>();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            const Value &el = cells::at(s, i);
            if (!el.isText()) {
                throw Error("Input must be text or cell array of char vectors",
                            0, 0, "strlength", "", "numkit:strlength:unsupportedType");
            }
            if (el.isString() && el.numel() == 1u && strings::isMissing(el, 0u))
                rd[i] = keel::Limits<keel::f64>::quiet_nan();
            else if (el.isChar() && el.dims().rows() > 1u)
                rd[i] = keel::as<keel::f64>(el.numel());
            else
                rd[i] = textCharLen(el.asStringRef());
        }
        return result;
    }
    if (s.isChar()) {
        if (s.dims().rows() <= 1u)
            return Value::scalar(textCharLen(s.asStringRef()), mr);
        return Value::scalar(keel::as<keel::f64>(s.numel()), mr);
    }
    throw Error("Input must be a string or char array", 0, 0, "strlength", "",
                "numkit:strlength:unsupportedType");
}

Value vectorize(const Value &x, keel::Allocator *mr)
{
    Value textVal = x;
    if (x.isNumeric()) {
        textVal = numkit::toChar(x, mr);
    } else if (!x.isText()) {
        throw Error("vectorize: input must be a character vector, string, or numeric code array",
                    0, 0, "vectorize", "", "numkit:vectorize:badInput");
    }
    const keel::StringRef src = textVal.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::String out(scratch.allocator());
    out.reserve(src.size() + 8u);
    for (keel::usize i = 0u; i < src.size(); ++i) {
        const char ch = src[i];
        if ((ch == '*' || ch == '/' || ch == '^') && (out.empty() || out.back() != '.')) {
            out.push_back('.');
        }
        out.push_back(ch);
    }
    if (x.isString()) {
        return strings::scalar(out.as_ref(), mr);
    }
    return Value::fromString(out.as_ref(), mr);
}

} // namespace numkit::str
