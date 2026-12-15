// src/str_num_fmt.cpp
//
// Numeric-to-text formatting functions: num2str, int2str.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/number.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/text_format.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/coercions.hpp>

namespace numkit::str {

namespace {

keel::String num2strComplexScalar(keel::c64 z, keel::i32 precOverride,
                                  keel::Allocator *alloc = keel::default_allocator())
{
    const keel::f64 re = z.real();
    const keel::f64 im = z.imag();
    keel::i32 prec = precOverride;
    if (prec < 1) {
        const keel::f64 M = keel::max(keel::abs(re), keel::abs(im));
        prec = 5;
        if (M != 0.0) {
            const keel::i32 e = keel::as<keel::i32>(keel::floor(keel::log10(M)));
            prec = (e > 0 ? e : 0) + 5;
        }
    }
    if (prec > 99) prec = 99;
    char bufRe[64];
    const keel::f64 rv = (re == 0.0) ? 0.0 : re;
    const keel::StringRef reStr = keel::format_f64_general_to(rv, prec, bufRe);
    if (im == 0.0) {
        return keel::String::from(reStr, alloc);
    }
    char bufIm[64];
    keel::f64 iv = keel::abs(im);
    if (iv == 0.0) iv = 0.0;
    const keel::StringRef imStr = keel::format_f64_general_to(iv, prec, bufIm);
    keel::String s(alloc);
    s.append(reStr);
    s.push_back(im < 0.0 ? '-' : '+');
    s.append(imStr);
    s.push_back('i');
    return s;
}

keel::String num2strComplexArray(const Value &x, keel::i32 precOverride,
                                 keel::Allocator *alloc = keel::default_allocator())
{
    const keel::usize rows = x.dims().rows();
    const keel::usize cols = x.dims().cols();
    if (rows * cols == 0u) return keel::String(alloc);
    keel::ArenaTemp scratch = keel::get_scratch(alloc);
    const keel::ArrayRef<keel::c64> cxv = coerce::viewComplex(x, scratch);
    const keel::c64 *d = cxv.data();

    bool anyImag = false;
    bool allInt = true;
    keel::f64 maxAbs = 0.0;
    for (keel::usize i = 0u; i < rows * cols; ++i) {
        if (d[i].imag() != 0.0) anyImag = true;
        if (d[i].real() != keel::floor(d[i].real())) allInt = false;
        maxAbs = keel::max(maxAbs, keel::max(keel::abs(d[i].real()), keel::abs(d[i].imag())));
    }
    if (!anyImag) {
        auto *salloc = scratch.allocator();
        keel::Array<keel::String> cells(salloc);
        cells.reserve(rows * cols);
        keel::usize wmax = 0u;
        for (keel::usize i = 0u; i < rows * cols; ++i) {
            keel::String s = num2strComplexScalar(d[i], precOverride, salloc);
            wmax = keel::max(wmax, s.size());
            cells.push_back(keel::move(s));
        }
        const keel::usize W = allInt ? (wmax + 2u)
                                     : (keel::as<keel::usize>(keel::max(0, keel::as<keel::i32>(keel::floor(keel::log10(maxAbs > 0.0 ? maxAbs : 1.0))))) + 5u + 7u);
        keel::String out(salloc);
        for (keel::usize r = 0u; r < rows; ++r) {
            if (r > 0u) out.push_back('\n');
            for (keel::usize c = 0u; c < cols; ++c) {
                const keel::String &s = cells[r + c * rows];
                const keel::usize pad = W > s.size() ? W - s.size() : 0u;
                if (allInt) {
                    out.append(s.as_ref());
                    for (keel::usize k = 0u; k < pad; ++k) {
                        out.push_back(' ');
                    }
                } else {
                    for (keel::usize k = 0u; k < pad; ++k) {
                        out.push_back(' ');
                    }
                    out.append(s.as_ref());
                }
            }
        }
        const keel::StringRef outRef = out.as_ref();
        keel::Array<keel::StringRef> lines(salloc);
        keel::usize pos = 0u;
        while (pos <= outRef.size()) {
            const keel::StringRef rem = outRef.substr(pos, outRef.size() - pos);
            const keel::usize nl = rem.find('\n');
            if (nl == keel::kInvalidIndex) {
                lines.push_back(rem);
                break;
            }
            lines.push_back(rem.substr(0u, nl));
            pos += nl + 1u;
        }
        keel::usize commonLead = lines.empty() ? 0u : lines[0].size();
        keel::usize commonTrail = lines.empty() ? 0u : lines[0].size();
        keel::for_each(lines, [&](keel::StringRef L) {
            keel::usize a = 0u;
            while (a < L.size() && L[a] == ' ') {
                ++a;
            }
            commonLead = keel::min(commonLead, a);
            keel::usize b = 0u;
            if (a < L.size()) {
                while (b < L.size() && L[L.size() - 1u - b] == ' ') {
                    ++b;
                }
            }
            commonTrail = keel::min(commonTrail, b);
        });
        keel::String stripped(alloc);
        for (keel::usize i = 0u; i < lines.size(); ++i) {
            if (i > 0u) stripped.push_back('\n');
            const keel::usize e = lines[i].size() > commonTrail ? lines[i].size() - commonTrail : 0u;
            stripped.append(lines[i].substr(commonLead, e > commonLead ? e - commonLead : 0u));
        }
        return stripped;
    }
    keel::String out(alloc);
    for (keel::usize r = 0u; r < rows; ++r) {
        if (r > 0u) out.push_back('\n');
        for (keel::usize c = 0u; c < cols; ++c) {
            if (c > 0u) out.append("   ");
            const keel::c64 z = d[r + c * rows];
            char buf[64], buf2[64];
            out.append(keel::format_f64_general_to(z.real(), 6, buf));
            out.push_back((z.imag() < 0.0) ? '-' : '+');
            out.append(keel::format_f64_general_to(keel::abs(z.imag()), 6, buf2));
            out.push_back('i');
        }
    }
    return out;
}

keel::String num2strArrayFormat(const Value &x, keel::i32 N)
{
    if (N >= 1) {
        keel::i32 p = N;
        if (p > 99) p = 99;
        return keel::format("%{}.{}g", p + 7, p);
    }
    keel::f64 maxabs = 0.0;
    bool allInt = true;
    keel::i32 maxChars = 1;
    keel::ArenaTemp scratch = keel::get_scratch(nullptr);
    const auto dv = coerce::viewDouble(x, scratch);
    keel::for_each(dv, [&](keel::f64 v) {
        if (!keel::is_finite(v)) {
            allInt = false;
            return;
        }
        const keel::f64 a = keel::abs(v);
        if (a > maxabs) maxabs = a;
        if (v != keel::floor(v)) allInt = false;
        char b[64];
        const keel::i32 len = keel::as<keel::i32>(keel::format_f64_fixed_to(a, 0, b).size());
        if (len > maxChars) maxChars = len;
    });
    if (allInt) {
        return keel::format("%{}.0f", maxChars + 2);
    }
    keel::i32 p = 5;
    if (maxabs != 0.0) {
        const keel::i32 e = keel::as<keel::i32>(keel::floor(keel::log10(maxabs)));
        p = (e > 0 ? e : 0) + 5;
    }
    if (p > 99) p = 99;
    return keel::format("%{}.{}g", p + 7, p);
}

Value charMatrixFromLines(keel::StringRef s, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::StringRef> lines(scratch.allocator());
    keel::usize pos = 0u;
    while (true) {
        const keel::StringRef rem = s.substr(pos, s.size() - pos);
        const keel::usize nl = rem.find('\n');
        if (nl == keel::kInvalidIndex) {
            lines.push_back(rem);
            break;
        }
        lines.push_back(rem.substr(0u, nl));
        pos += nl + 1u;
    }
    if (lines.size() <= 1u) {
        return Value::fromString(s, mr);
    }
    keel::usize maxW = 0u;
    keel::for_each(lines, [&](keel::StringRef L) { maxW = keel::max(maxW, L.size()); });
    auto m = Value::matrix(lines.size(), maxW, ValueType::CHAR, mr);
    char *dst = m.dataMut<char>();
    for (keel::usize r = 0u; r < lines.size(); ++r) {
        for (keel::usize c = 0u; c < maxW; ++c) {
            dst[c * lines.size() + r] = (c < lines[r].size()) ? lines[r][c] : ' ';
        }
    }
    return m;
}

} // namespace

Value num2str(const Value &x, keel::Allocator *mr)
{
    if (x.isComplex()) {
        if (!x.isScalar()) {
            const keel::String layout = num2strComplexArray(x, -1);
            return charMatrixFromLines(layout.as_ref(), mr);
        }
        return Value::fromString(num2strComplexScalar(coerce::toComplex(x), -1), mr);
    }
    if (x.isEmpty()) return Value::fromString("", mr);
    if (!x.isScalar()) {
        const keel::String afmt = num2strArrayFormat(x, -1);
        return num2str(x, afmt.as_ref(), mr);
    }
    const keel::f64 v = x.toScalar();
    if (keel::is_nan(v)) return Value::fromString("NaN", mr);
    if (keel::is_inf(v)) return Value::fromString(v < 0.0 ? "-Inf" : "Inf", mr);
    keel::i32 prec = 5;
    if (v != 0.0) {
        const keel::i32 e = keel::as<keel::i32>(keel::floor(keel::log10(keel::abs(v))));
        prec = (e > 0 ? e : 0) + 5;
    }
    char buf[512];
    return Value::fromString(keel::format_f64_general_to(v, prec, buf), mr);
}

Value num2str(const Value &x, keel::i32 N, keel::Allocator *mr)
{
    if (x.isComplex()) {
        const keel::i32 n = (N < 1) ? 1 : N;
        if (!x.isScalar()) {
            const keel::String layout = num2strComplexArray(x, n);
            return charMatrixFromLines(layout.as_ref(), mr);
        }
        return Value::fromString(num2strComplexScalar(coerce::toComplex(x), n), mr);
    }
    if (x.isEmpty()) return Value::fromString("", mr);
    if (!x.isScalar()) {
        const keel::String afmt = num2strArrayFormat(x, N);
        return num2str(x, afmt.as_ref(), mr);
    }
    const keel::f64 v = x.toScalar();
    const keel::i32 n = keel::clamp(N, 1, 99);
    char buf[256];
    return Value::fromString(keel::format_f64_general_to(v, n, buf), mr);
}

Value num2str(const Value &x, keel::StringRef fmt, keel::Allocator *mr)
{
    if (x.isComplex()) {
        if (!x.isScalar()) {
            const keel::usize rows = x.dims().rows();
            const keel::usize cols = x.dims().cols();
            if (rows * cols == 0u) return Value::fromString("", mr);
            keel::ArenaTemp scratch = keel::get_scratch(mr);
            const keel::ArrayRef<keel::c64> cxv = coerce::viewComplex(x, scratch);
            const keel::c64 *d = cxv.data();
            auto *salloc = scratch.allocator();
            keel::Array<keel::String> cells(rows * cols, salloc);
            keel::Array<keel::usize> w(cols, keel::usize{0u}, salloc);
            for (keel::usize r = 0u; r < rows; ++r) {
                for (keel::usize c = 0u; c < cols; ++c) {
                    const keel::c64 z = d[r + c * rows];
                    keel::String s = num2str(Value::scalar(z.real(), mr), fmt, mr).toString();
                    if (z.imag() != 0.0) {
                        s.push_back(z.imag() < 0.0 ? '-' : '+');
                        const keel::String si =
                            num2str(Value::scalar(keel::abs(z.imag()), mr), fmt, mr).toString();
                        s.append(si.as_ref());
                        s.push_back('i');
                    }
                    w[c] = keel::max(w[c], s.size());
                    cells[r * cols + c] = keel::move(s);
                }
            }
            keel::String out(salloc);
            for (keel::usize r = 0u; r < rows; ++r) {
                if (r > 0u) out.push_back('\n');
                for (keel::usize c = 0u; c < cols; ++c) {
                    if (c > 0u) out.push_back(' ');
                    const keel::String &cell = cells[r * cols + c];
                    for (keel::usize k = 0u; k < w[c] - cell.size(); ++k) {
                        out.push_back(' ');
                    }
                    out.append(cell.as_ref());
                }
            }
            return Value::fromString(out, mr);
        }
        const keel::c64 z = coerce::toComplex(x);
        keel::String s = num2str(Value::scalar(z.real(), mr), fmt, mr).toString();
        if (z.imag() == 0.0) return Value::fromString(s, mr);
        s.push_back(z.imag() < 0.0 ? '-' : '+');
        const keel::String si =
            num2str(Value::scalar(keel::abs(z.imag()), mr), fmt, mr).toString();
        s.append(si.as_ref());
        s.push_back('i');
        return Value::fromString(s, mr);
    }

    const keel::usize nrows = x.dims().rows();
    const keel::usize ncols = x.dims().cols();
    if (nrows * ncols == 0u) return Value::fromString("", mr);

    Value fmtVal = Value::fromString(fmt, mr);
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto *salloc = scratch.allocator();
    auto rawRows = keel::Array<keel::String>(salloc);
    rawRows.reserve(nrows);

    const auto xv = coerce::viewDouble(x, scratch);
    for (keel::usize r = 0u; r < nrows; ++r) {
        Value rowv = Value::matrix(1u, ncols, ValueType::DOUBLE, mr);
        keel::f64 *rd = rowv.dataMut<keel::f64>();
        for (keel::usize c = 0u; c < ncols; ++c) {
            rd[c] = xv[c * nrows + r];
        }
        keel::ArrayRef<Value> args(&rowv, 1u);
        rawRows.push_back(::numkit::sprintfValue(fmtVal, args, mr).toString());
    }

    auto leadingWS = [](keel::StringRef s) {
        keel::usize k = 0u;
        while (k < s.size() && (s[k] == ' ' || s[k] == '\t')) {
            ++k;
        }
        return k;
    };
    auto trailingWS = [](keel::StringRef s) {
        keel::usize k = 0u;
        while (k < s.size() && (s[s.size() - 1u - k] == ' ' || s[s.size() - 1u - k] == '\t')) {
            ++k;
        }
        return k;
    };

    keel::usize kLead = keel::kInvalidIndex;
    keel::usize kTrail = keel::kInvalidIndex;
    keel::for_each(rawRows, [&](const keel::String &s) {
        kLead = keel::min(kLead, leadingWS(s.as_ref()));
        kTrail = keel::min(kTrail, trailingWS(s.as_ref()));
    });
    if (kLead == keel::kInvalidIndex) kLead = 0u;
    if (kTrail == keel::kInvalidIndex) kTrail = 0u;

    keel::Array<keel::StringRef> rows(salloc);
    rows.reserve(nrows);
    keel::usize maxW = 0u;
    keel::for_each(rawRows, [&](const keel::String &s) {
        const keel::usize len = s.size();
        const keel::StringRef trimmed = (kLead + kTrail >= len)
            ? keel::StringRef("", 0u)
            : s.as_ref().substr(kLead, len - kLead - kTrail);
        rows.push_back(trimmed);
        maxW = keel::max(maxW, trimmed.size());
    });

    if (nrows == 1u) return Value::fromString(rows[0], mr);
    auto m = Value::matrix(nrows, maxW, ValueType::CHAR, mr);
    char *dst = m.dataMut<char>();
    for (keel::usize r = 0u; r < nrows; ++r) {
        for (keel::usize c = 0u; c < maxW; ++c) {
            dst[c * nrows + r] = (c < rows[r].size()) ? rows[r][c] : ' ';
        }
    }
    return m;
}

Value num2str(const Value &x, const Value &spec, keel::Allocator *mr)
{
    if (spec.isUnset()) return num2str(x, mr);
    if (spec.isText()) return num2str(x, spec.toString(), mr);
    return num2str(x, argcheck::expectedInteger(
        argcheck::expectedReal(spec, 1, "precision", "num2str"), 1, "precision", "num2str"), mr);
}

Value int2str(const Value &x, keel::Allocator *mr)
{
    if (!x.isEmpty() && !x.isScalar() && !x.dims().is3D()) {
        const keel::usize n = x.numel();
        const bool cplx = x.isComplex();
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::f64> xv =
            cplx ? keel::ArrayRef<keel::f64>{} : coerce::viewDouble(x, scratch);
        const keel::ArrayRef<keel::c64> cxv =
            cplx ? coerce::viewComplex(x, scratch) : keel::ArrayRef<keel::c64>{};
        Value rounded = Value::matrix(x.dims().rows(), x.dims().cols(), ValueType::DOUBLE, mr);
        keel::f64 *rd = rounded.dataMut<keel::f64>();
        keel::f64 maxabs = 0.0;
        for (keel::usize i = 0u; i < n; ++i) {
            const keel::f64 vi = cplx ? cxv[i].real() : xv[i];
            keel::f64 r = keel::is_finite(vi) ? keel::round(vi) : vi;
            if (r == 0.0) r = 0.0;
            rd[i] = r;
            if (keel::is_finite(r) && keel::abs(r) > maxabs) maxabs = keel::abs(r);
        }
        keel::i32 ndigits = 1;
        if (maxabs >= 1.0) {
            ndigits = keel::as<keel::i32>(keel::floor(keel::log10(maxabs))) + 1;
        }
        const keel::String fmt = keel::format("%{}.0f", ndigits + 2);
        return num2str(rounded, fmt.as_ref(), mr);
    }
    if (x.isEmpty()) return Value::fromString("", mr);

    const keel::f64 v = x.isComplex() ? coerce::toComplex(x).real() : x.toScalar();
    if (keel::is_nan(v)) return Value::fromString("NaN", mr);
    if (keel::is_inf(v)) return Value::fromString(v < 0.0 ? "-Inf" : "Inf", mr);
    keel::f64 r = keel::round(v);
    if (r == 0.0) r = 0.0;
    char buf[64];
    return Value::fromString(keel::format_f64_fixed_to(r, 0, buf), mr);
}

} // namespace numkit::str
