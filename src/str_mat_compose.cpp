// src/str_mat_compose.cpp
//
// Matrix literal serialization (mat2str) and cyclic format composition (compose).

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/number.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/text_format.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_type.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>
#include <numkit/value/coercions.hpp>

namespace numkit::str {

Value mat2str(const Value &x, keel::Allocator *mr)
{
    return mat2str(x, 15, mr);
}

Value mat2str(const Value &x, keel::i32 precision, keel::Allocator *mr)
{
    if (x.isChar()) {
        if (x.dims().ndim() > 2u) {
            throw Error("mat2str: only 2-D inputs are supported",
                        0, 0, "mat2str", "", "numkit:mat2str:rank");
        }
        const keel::usize R = x.dims().rows();
        const keel::usize C = x.dims().cols();
        const keel::ArrayRef<char> cd = x.span<char>();
        auto appendQuotedRow = [&](keel::String &dst, keel::usize r) {
            dst.push_back('\'');
            const keel::usize cols = (R == 0u) ? 0u : C;
            for (keel::usize c = 0u; c < cols; ++c) {
                const char ch = cd[c * R + r];
                if (ch == '\'') dst.push_back('\'');
                dst.push_back(ch);
            }
            dst.push_back('\'');
        };
        if (R <= 1u) {
            keel::String s;
            appendQuotedRow(s, 0u);
            return Value::fromString(s, mr);
        }
        keel::String out;
        out.push_back('[');
        for (keel::usize r = 0u; r < R; ++r) {
            if (r > 0u) out.push_back(';');
            appendQuotedRow(out, r);
        }
        out.push_back(']');
        return Value::fromString(out, mr);
    }

    if (x.isEmpty()) return Value::fromString("[]", mr);
    const auto &d = x.dims();
    if (d.ndim() > 2u) {
        throw Error("mat2str: only 2-D inputs are supported",
                    0, 0, "mat2str", "", "numkit:mat2str:rank");
    }
    const keel::usize R = d.rows();
    const keel::usize C = d.cols();

    if (x.isLogical()) {
        auto fmtL = [](bool v) -> keel::StringRef { return v ? "true" : "false"; };
        if (x.isScalar()) return Value::fromString(fmtL(x.toScalar() != 0.0), mr);
        const keel::u8 *ld = x.logicalSpan().data();
        keel::String out;
        out.push_back('[');
        for (keel::usize r = 0u; r < R; ++r) {
            if (r > 0u) out.push_back(';');
            for (keel::usize c = 0u; c < C; ++c) {
                if (c > 0u) out.push_back(' ');
                out.append(fmtL(ld[c * R + r] != 0u));
            }
        }
        out.push_back(']');
        return Value::fromString(out, mr);
    }

    const keel::i32 prec = keel::clamp(precision, 1, 99);
    auto appendFmt = [prec](keel::String &dst, keel::f64 v) {
        if (v == 0.0) v = 0.0;
        char buf[64];
        dst.append(keel::format_f64_general_to(v, prec, buf));
    };

    if (x.isComplex()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::c64> cxv = coerce::viewComplex(x, scratch);
        const keel::c64 *cd = cxv.data();
        auto appendFmtC = [&](keel::String &dst, const keel::c64 &z) {
            const keel::f64 im = z.imag();
            appendFmt(dst, z.real());
            if (im != 0.0) {
                dst.push_back(im < 0.0 ? '-' : '+');
                appendFmt(dst, im < 0.0 ? -im : im);
                dst.push_back('i');
            }
        };
        if (x.isScalar()) {
            keel::String s;
            appendFmtC(s, cd[0]);
            return Value::fromString(s, mr);
        }
        keel::String out;
        out.reserve(x.numel() * keel::as<keel::usize>(prec + 8) + R + 4u);
        out.push_back('[');
        for (keel::usize r = 0u; r < R; ++r) {
            if (r > 0u) out.push_back(';');
            for (keel::usize c = 0u; c < C; ++c) {
                if (c > 0u) out.push_back(' ');
                appendFmtC(out, cd[c * R + r]);
            }
        }
        out.push_back(']');
        return Value::fromString(out, mr);
    }

    if (x.isScalar()) {
        keel::String s;
        appendFmt(s, x.toScalar());
        return Value::fromString(s, mr);
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto xv = coerce::viewDouble(x, scratch);
    keel::String out;
    out.reserve(R * C * keel::as<keel::usize>(prec + 4) + R + 4u);
    out.push_back('[');
    for (keel::usize r = 0u; r < R; ++r) {
        if (r > 0u) out.push_back(';');
        for (keel::usize c = 0u; c < C; ++c) {
            if (c > 0u) out.push_back(' ');
            appendFmt(out, xv[c * R + r]);
        }
    }
    out.push_back(']');
    return Value::fromString(out, mr);
}

Value mat2str(const Value &x, const Value &opt1, const Value &opt2, keel::Allocator *mr)
{
    keel::i32 prec = 15;
    bool withClass = false;
    auto processOpt = [&](const Value &a) {
        if (a.isUnset()) return;
        if (a.isText()) {
            keel::String s = a.toString();
            s.to_ascii_lower_in_place();
            if (s == "class") {
                withClass = true;
            } else {
                throw Error(keel::format("mat2str: unrecognized option '{}'", s),
                            0, 0, "mat2str", "", "numkit:mat2str:badOpt");
            }
        } else if (!a.isEmpty()) {
            prec = argcheck::expectedInteger(
                argcheck::expectedReal(a, 2, "precision", "mat2str"), 2, "precision", "mat2str");
        }
    };
    processOpt(opt1);
    processOpt(opt2);
    Value r = mat2str(x, prec, mr);
    if (withClass) {
        const keel::String wrapped = keel::format("{}({})", mtypeName(x.type()), r.toString());
        r = Value::fromString(wrapped, mr);
    }
    return r;
}

Value compose(const Value &fmt, const Value &x, keel::Allocator *mr)
{
    return compose(fmt, x, keel::ArrayRef<Value>{}, mr);
}

Value compose(const Value &fmt, const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    if (!fmt.isText()) {
        throw Error("compose: format must be a char or string",
                    0, 0, "compose", "", "numkit:compose:badFmt");
    }
    const bool wantString = fmt.isString();
    if (x.isUnset() && opts.empty()) {
        const keel::StringRef fmtRef = fmt.asStringRef();
        const keel::String tr = ::numkit::formatOnce(fmtRef, {}, 0u, true);
        if (wantString) {
            return strings::scalar(tr.as_ref(), mr);
        }
        auto out = cells::create(1u, 1u, mr);
        cells::atMut(out, 0u) = tr.empty() ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
                                    : Value::fromString(tr.as_ref(), mr);
        return out;
    }

    const keel::StringRef fmtRef = fmt.asStringRef();
    const keel::usize M = keel::max<keel::usize>(1u, ::numkit::countFormatSpecs(fmtRef));

    if (opts.empty()) {
        const auto &dims = x.dims();
        const keel::usize R = dims.rows();
        const keel::usize C = dims.cols();
        const keel::usize outCols = (C == 0u) ? 0u : (C + M - 1u) / M;

        auto buildResult = [&](keel::usize rows, keel::usize cols) -> Value {
            return wantString ? strings::array(rows, cols, mr) : cells::create(rows, cols, mr);
        };
        auto setElem = [&](Value &v, keel::usize idx, keel::StringRef s) {
            if (wantString) strings::elemSet(v, idx, s);
            else cells::atMut(v, idx) = Value::fromString(s, mr);
        };

        if (R == 0u || C == 0u) return buildResult(R, outCols);

        Value result = buildResult(R, outCols);
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::f64> xdv =
            x.isNumeric() ? coerce::viewDouble(x, scratch) : keel::ArrayRef<keel::f64>{};
        auto elemAt = [&](keel::usize idx) -> Value {
            if (x.isNumeric()) return Value::scalar(xdv[idx], mr);
            if (x.isLogical()) return Value::logicalScalar(x.logicalSpan().data()[idx] != 0u, mr);
            if (x.isString()) return strings::scalar(strings::elemRef(x, idx), mr);
            if (x.isCell()) return cells::at(x, idx);
            return Value::scalar(0.0, mr);
        };
        keel::Array<Value> chunk(scratch.allocator());
        chunk.reserve(M);
        for (keel::usize r = 0u; r < R; ++r) {
            for (keel::usize j = 0u; j < outCols; ++j) {
                chunk.clear();
                for (keel::usize k = 0u; k < M; ++k) {
                    const keel::usize col = j * M + k;
                    if (col < C) {
                        chunk.push_back(elemAt(col * R + r));
                    }
                }
                const keel::String s =
                    ::numkit::formatOnce(fmtRef, {chunk.data(), chunk.size()}, 0u, true);
                setElem(result, j * R + r, s.as_ref());
            }
        }
        return result;
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<const Value *> argPtrs(scratch.allocator());
    argPtrs.reserve(1u + opts.size());
    argPtrs.push_back(&x);
    for (const auto &o : opts) argPtrs.push_back(&o);

    keel::usize R = 1u;
    for (const Value *vp : argPtrs) {
        if (!vp->isScalar() && vp->dims().rows() > 1u)
            R = keel::max<keel::usize>(R, vp->dims().rows());
    }
    Value result = wantString ? strings::array(R, 1u, mr) : cells::create(R, 1u, mr);
    keel::Array<Value> rowVals(scratch.allocator());
    rowVals.reserve(argPtrs.size());
    for (keel::usize r = 0u; r < R; ++r) {
        rowVals.clear();
        for (const Value *vp : argPtrs) {
            const Value &v = *vp;
            const keel::usize idx = (v.numel() <= 1u) ? 0u : (r % v.numel());
            if (v.isString()) {
                rowVals.push_back(strings::scalar(strings::elemRef(v, idx), mr));
            } else if (v.isChar()) {
                rowVals.push_back(v);
            } else if (v.isCell()) {
                rowVals.push_back(cells::at(v, idx));
            } else if (v.isNumeric() || v.isLogical()) {
                const keel::ArrayRef<keel::f64> dv = coerce::viewDouble(v, scratch);
                rowVals.push_back(Value::scalar(dv[idx], mr));
            } else {
                rowVals.push_back(v);
            }
        }
        const keel::String s =
            ::numkit::formatOnce(fmtRef, {rowVals.data(), rowVals.size()}, 0u, true);
        if (wantString) strings::elemSet(result, r, s.as_ref());
        else cells::atMut(result, r) = Value::fromString(s.as_ref(), mr);
    }
    return result;
}

} // namespace numkit::str
