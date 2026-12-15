// src/str_conv.cpp
//
// Text-to-number parsing and char/string container conversions.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/number.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/datatypes.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>
#include <numkit/value/struct_ops.hpp>

namespace numkit::str {

namespace {

keel::f64 strtodFull(keel::StringRef t, keel::f64 defVal)
{
    if (t.empty()) {
        return defVal;
    }
    auto parsed = keel::parse_f64(t);
    if (!parsed.is_ok()) {
        return keel::Limits<keel::f64>::quiet_nan();
    }
    return parsed.value();
}

struct Str2DoubleResult {
    keel::f64 re;
    keel::f64 im;
    bool isComplex;
};

Str2DoubleResult str2doubleParse(keel::StringRef str)
{
    const keel::f64 nan = keel::Limits<keel::f64>::quiet_nan();
    auto isWs = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
    };
    keel::String tBuf;
    tBuf.reserve(str.size());
    keel::for_each(str.data(), str.size(), [&](char c) {
        if (c != ',') {
            tBuf.push_back(c);
        }
    });
    keel::usize b = 0u;
    while (b < tBuf.size() && isWs(tBuf[b])) {
        ++b;
    }
    if (b == tBuf.size()) {
        return {nan, 0.0, false};
    }
    keel::usize e = tBuf.size() - 1u;
    while (e > b && isWs(tBuf[e])) {
        --e;
    }
    const keel::StringRef t = tBuf.as_ref().substr(b, e - b + 1u);

    const char last = t[t.size() - 1u];
    if (last != 'i' && last != 'j') {
        return {strtodFull(t, nan), 0.0, false};
    }

    keel::String c2;
    c2.reserve(t.size());
    keel::for_each(t.data(), t.size(), [&](char ch) {
        if (!isWs(ch)) {
            c2.push_back(ch);
        }
    });
    const keel::StringRef body = c2.as_ref().substr(0u, c2.size() - 1u);
    keel::usize split = keel::kInvalidIndex;
    for (keel::usize k = body.size(); k > 1u && split == keel::kInvalidIndex;) {
        --k;
        const char c = body[k];
        if ((c == '+' || c == '-') && body[k - 1u] != 'e' && body[k - 1u] != 'E') {
            split = k;
        }
    }

    auto parseImag = [&](keel::StringRef is) -> keel::f64 {
        keel::StringRef m = is;
        keel::f64 sign = 1.0;
        if (!m.empty() && (m[0] == '+' || m[0] == '-')) {
            if (m[0] == '-') sign = -1.0;
            m = m.substr(1u, m.size() - 1u);
        }
        if (m.empty()) return sign;
        return sign * strtodFull(m, nan);
    };

    if (split == keel::kInvalidIndex) {
        return {0.0, parseImag(body), true};
    }
    const keel::f64 re = strtodFull(body.substr(0u, split), nan);
    const keel::f64 im = parseImag(body.substr(split, body.size() - split));
    return {re, im, true};
}

} // namespace

Value str2double(const Value &s, keel::Allocator *mr)
{
    const keel::f64 nan = keel::Limits<keel::f64>::quiet_nan();

    if (s.isCell() || (s.isString() && s.numel() != 1u)) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        const keel::usize n = s.numel();
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        keel::Array<Str2DoubleResult> res(n, scratch.allocator());
        bool anyComplex = false;
        for (keel::usize i = 0u; i < n; ++i) {
            if (s.isCell()) {
                const Value &el = cells::at(s, i);
                res[i] = el.isText()
                             ? str2doubleParse(el.asStringRef())
                             : Str2DoubleResult{nan, 0.0, false};
            } else {
                res[i] = str2doubleParse(strings::elemRef(s, i));
            }
            anyComplex = anyComplex || res[i].isComplex;
        }
        if (anyComplex) {
            Value out = Value::matrix(r, c, ValueType::COMPLEX, mr);
            keel::c64 *od = out.dataMut<keel::c64>();
            for (keel::usize i = 0u; i < n; ++i) {
                od[i] = keel::c64(res[i].re, res[i].im);
            }
            return out;
        }
        Value out = Value::matrix(r, c, ValueType::DOUBLE, mr);
        keel::f64 *od = out.dataMut<keel::f64>();
        for (keel::usize i = 0u; i < n; ++i) {
            od[i] = res[i].re;
        }
        return out;
    }

    const Str2DoubleResult res = str2doubleParse(s.asStringRef());
    if (res.isComplex) {
        Value out = Value::matrix(1u, 1u, ValueType::COMPLEX, mr);
        out.dataMut<keel::c64>()[0] = keel::c64(res.re, res.im);
        return out;
    }
    return Value::scalar(res.re, mr);
}

Value convertCharsToStrings(const Value &x, keel::Allocator *mr)
{
    if (x.isString()) return x;
    if (x.isChar()) return strings::scalar(x.asStringRef(), mr);
    if (x.isCell()) {
        bool allChar = true;
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            if (!cells::at(x, i).isChar()) {
                allChar = false;
                break;
            }
        }
        const auto &d = x.dims();
        if (allChar) {
            Value out = d.is3D()
                ? strings::array3D(d.rows(), d.cols(), d.pages(), mr)
                : strings::array(d.rows(), d.cols(), mr);
            for (keel::usize i = 0u; i < x.numel(); ++i)
                strings::elemSet(out, i, cells::at(x, i).asStringRef());
            return out;
        }
        auto c = d.is3D()
                    ? cells::create3D(d.rows(), d.cols(), d.pages(), mr)
                    : cells::create(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            const auto &e = cells::at(x, i);
            cells::atMut(c, i) = e.isChar() ? strings::scalar(e.asStringRef(), mr) : e;
        }
        return c;
    }
    return x;
}

Value convertCharsToStrings(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    keel::unused(opts);
    return convertCharsToStrings(x, mr);
}

void convertCharsToStrings(const Value &x, keel::ArrayRef<Value> opts,
                           keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    const keel::usize nIn = 1u + opts.size();
    if (outs.size() > nIn) {
        throw Error("convertCharsToStrings: too many output arguments",
                    0, 0, "convertCharsToStrings", "", "numkit:convertCharsToStrings:nargout");
    }
    if (!outs.empty())
        outs[0] = convertCharsToStrings(x, mr);
    for (keel::usize i = 1u; i < outs.size(); ++i)
        outs[i] = convertCharsToStrings(opts[i - 1u], mr);
}

Value convertStringsToChars(const Value &x, keel::Allocator *mr)
{
    if (x.isChar()) return x;
    if (x.isString()) {
        if (x.numel() == 1u) {
            if (strings::isMissing(x, 0u) || strings::elemRef(x, 0u).empty())
                return Value::matrix(0u, 0u, ValueType::CHAR, mr);
            return Value::fromString(strings::elemRef(x, 0u), mr);
        }
        const auto &d = x.dims();
        auto c = d.is3D()
                    ? cells::create3D(d.rows(), d.cols(), d.pages(), mr)
                    : cells::create(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            cells::atMut(c, i) = (strings::isMissing(x, i) || strings::elemRef(x, i).empty())
                ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
                : Value::fromString(strings::elemRef(x, i), mr);
        }
        return c;
    }
    if (x.isCell()) {
        const auto &d = x.dims();
        auto c = d.is3D()
                    ? cells::create3D(d.rows(), d.cols(), d.pages(), mr)
                    : cells::create(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            const auto &e = cells::at(x, i);
            cells::atMut(c, i) = e.isString() ? convertStringsToChars(e, mr) : e;
        }
        return c;
    }
    return x;
}

Value convertStringsToChars(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    keel::unused(opts);
    return convertStringsToChars(x, mr);
}

void convertStringsToChars(const Value &x, keel::ArrayRef<Value> opts,
                           keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    const keel::usize nIn = 1u + opts.size();
    if (outs.size() > nIn) {
        throw Error("convertStringsToChars: too many output arguments",
                    0, 0, "convertStringsToChars", "", "numkit:convertStringsToChars:nargout");
    }
    if (!outs.empty())
        outs[0] = convertStringsToChars(x, mr);
    for (keel::usize i = 1u; i < outs.size(); ++i)
        outs[i] = convertStringsToChars(opts[i - 1u], mr);
}

Value convertContainedStringsToChars(const Value &v, keel::Allocator *mr)
{
    if (v.isString()) {
        if (v.numel() <= 1u) {
            return (strings::isMissing(v, 0u) || strings::elemRef(v, 0u).empty())
                ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
                : Value::fromString(strings::elemRef(v, 0u), mr);
        }
        const auto &d = v.dims();
        auto c = cells::create(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < v.numel(); ++i) {
            cells::atMut(c, i) = (strings::isMissing(v, i) || strings::elemRef(v, i).empty())
                ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
                : Value::fromString(strings::elemRef(v, i), mr);
        }
        return c;
    }
    if (v.isCell()) {
        const auto &d = v.dims();
        auto c = d.is3D()
                    ? cells::create3D(d.rows(), d.cols(), d.pages(), mr)
                    : cells::create(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < v.numel(); ++i) {
            cells::atMut(c, i) = convertContainedStringsToChars(cells::at(v, i), mr);
        }
        return c;
    }
    if (v.isStruct() && !structs::isArray(v)) {
        auto s = structs::create(mr);
        for (const auto &entry : structs::fields(v)) {
            structs::fieldMut(s, entry.key) = convertContainedStringsToChars(entry.value, mr);
        }
        return s;
    }
    return v;
}

Value convertContainedStringsToChars(const Value &v, keel::ArrayRef<Value>, keel::Allocator *mr)
{
    return convertContainedStringsToChars(v, mr);
}

void convertContainedStringsToChars(const Value &v, keel::ArrayRef<Value> opts,
                                    keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    const keel::usize nIn = 1u + opts.size();
    if (outs.size() > nIn) {
        throw Error("convertContainedStringsToChars: too many output arguments",
                    0, 0, "convertContainedStringsToChars", "", "numkit:convertContainedStringsToChars:nargout");
    }
    if (!outs.empty())
        outs[0] = convertContainedStringsToChars(v, mr);
    for (keel::usize i = 1u; i < outs.size(); ++i)
        outs[i] = convertContainedStringsToChars(opts[i - 1u], mr);
}

void makeValidName(const Value &s, keel::ArrayRef<Value> opts,
                   keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    ::numkit::makeValidName(s, opts, outs, mr);
}

} // namespace numkit::str
