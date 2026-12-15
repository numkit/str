// src/str_classify.cpp
//
// Character classification, scalar string predicates, and choice validation.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/utf8.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>
#include <numkit/value/coercions.hpp>

namespace numkit::str {

namespace {

using CharPredFn = bool (*)(char);

Value applyCharPredScalar(keel::StringRef str, const Dims &dims, bool useDims,
                          CharPredFn pred, keel::Allocator *mr)
{
    if (useDims) {
        if (dims.numel() == 0u) {
            if (dims.ndim() == 2 && (dims.rows() == 0u || dims.rows() == 1u) && dims.cols() == 0u) {
                return Value::matrix(0u, 0u, ValueType::LOGICAL, mr);
            }
            return Value::forDims(dims, ValueType::LOGICAL, mr);
        }
        auto r = Value::forDimsUninit(dims, ValueType::LOGICAL, mr);
        keel::u8 *rd = r.logicalSpanMut().data();
        const keel::usize count = keel::min(str.size(), r.numel());
        for (keel::usize i = 0u; i < count; ++i) {
            rd[i] = pred(str[i]) ? 1u : 0u;
        }
        return r;
    }
    if (str.empty()) {
        return Value::matrix(0u, 0u, ValueType::LOGICAL, mr);
    }
    auto r = Value::matrixUninit(1u, str.size(), ValueType::LOGICAL, mr);
    keel::u8 *rd = r.logicalSpanMut().data();
    for (keel::usize i = 0u; i < str.size(); ++i) {
        rd[i] = pred(str[i]) ? 1u : 0u;
    }
    return r;
}

Value applyNumericCharPred(const Value &s, CharPredFn pred, keel::Allocator *mr)
{
    if (s.numel() == 0u) {
        return Value::forDims(s.dims(), ValueType::LOGICAL, mr);
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> vals = coerce::viewDouble(s, scratch);
    auto r = Value::forDimsUninit(s.dims(), ValueType::LOGICAL, mr);
    keel::u8 *rd = r.logicalSpanMut().data();
    for (keel::usize i = 0u; i < vals.size(); ++i) {
        const keel::f64 v = vals[i];
        bool hit = false;
        if (keel::is_finite(v) && v >= 0.0 && v <= 255.0 && v == keel::floor(v)) {
            hit = pred(keel::as<char>(keel::as<keel::u8>(v)));
        }
        rd[i] = hit ? 1u : 0u;
    }
    return r;
}

CharPredFn resolveStrPropPred(const Value &category)
{
    if (!category.isText()) {
        throw Error("isstrprop: category must be a string",
                    0, 0, "isstrprop", "", "numkit:isstrprop:cat");
    }
    const keel::StringRef cat = category.asStringRef();
    if (cat.equals_ignore_ascii_case("alpha")) return &keel::is_ascii_alpha;
    if (cat.equals_ignore_ascii_case("digit")) return &keel::is_ascii_digit;
    if (cat.equals_ignore_ascii_case("alphanum")) return &keel::is_ascii_alnum;
    if (cat.equals_ignore_ascii_case("lower")) return &keel::is_ascii_lower;
    if (cat.equals_ignore_ascii_case("upper")) return &keel::is_ascii_upper;
    if (cat.equals_ignore_ascii_case("punct")) return &keel::is_ascii_punct;
    if (cat.equals_ignore_ascii_case("space") || cat.equals_ignore_ascii_case("wspace")) {
        return &keel::is_ascii_space;
    }
    if (cat.equals_ignore_ascii_case("xdigit")) return &keel::is_ascii_hex_digit;
    if (cat.equals_ignore_ascii_case("cntrl")) return &keel::is_ascii_cntrl;
    if (cat.equals_ignore_ascii_case("graphic")) return &keel::is_ascii_graph;
    if (cat.equals_ignore_ascii_case("print")) return &keel::is_ascii_print;
    keel::String catLow = keel::String::from(cat);
    catLow.to_ascii_lower_in_place();
    throw Error(keel::format("isstrprop: unknown category '{}'", catLow.as_ref()),
                0, 0, "isstrprop", "", "numkit:isstrprop:badCat");
}

Value wrapInCell1x1(Value v, keel::Allocator *mr)
{
    auto c = cells::create(1u, 1u, mr);
    cells::atMut(c, 0u) = keel::move(v);
    return c;
}

} // namespace

Value isletter(const Value &s, keel::Allocator *mr)
{
    if (s.isChar()) {
        return applyCharPredScalar(s.asStringRef(), s.dims(), true, &keel::is_ascii_alpha, mr);
    }
    if (s.isString() && s.numel() == 1u) {
        if (strings::isMissing(s, 0u)) {
            return Value::matrix(0u, 0u, ValueType::LOGICAL, mr);
        }
        return applyCharPredScalar(strings::elemRef(s, 0u), s.dims(), false, &keel::is_ascii_alpha, mr);
    }
    if (s.isNumeric() || s.isLogical()) {
        return Value::forDims(s.dims(), ValueType::LOGICAL, mr);
    }
    throw Error("isletter: input must be char, scalar string, or numeric",
                0, 0, "isletter", "", "numkit:isletter:type");
}

Value isspace(const Value &s, keel::Allocator *mr)
{
    if (s.isChar()) {
        return applyCharPredScalar(s.asStringRef(), s.dims(), true, &keel::is_ascii_space, mr);
    }
    if (s.isString() && s.numel() == 1u) {
        if (strings::isMissing(s, 0u)) {
            return Value::matrix(0u, 0u, ValueType::LOGICAL, mr);
        }
        return applyCharPredScalar(strings::elemRef(s, 0u), s.dims(), false, &keel::is_ascii_space, mr);
    }
    if (s.isNumeric() || s.isLogical()) {
        return Value::forDims(s.dims(), ValueType::LOGICAL, mr);
    }
    throw Error("isspace: input must be char, scalar string, or numeric",
                0, 0, "isspace", "", "numkit:isspace:type");
}

Value isstrprop(const Value &s, const Value &category,
                keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    bool forceCell = false;
    const keel::StringRef kNames[] = {"ForceCellOutput"};
    argcheck::forEachNvPair(opts, 0u,
                            keel::ArrayRef<keel::StringRef>(kNames, 1u),
                            "isstrprop", "unknownOption",
                            [&](keel::usize, const Value &val) {
                                forceCell = val.toBool();
                            });

    const CharPredFn pred = resolveStrPropPred(category);

    if (s.isCell()) {
        Value out = detail::cellForDims(s.dims(), mr);
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            const Value &el = cells::at(s, i);
            if (el.isChar()) {
                cells::atMut(out, i) = applyCharPredScalar(el.asStringRef(), el.dims(), true, pred, mr);
            } else if (el.isString() && el.numel() == 1u) {
                cells::atMut(out, i) = strings::isMissing(el, 0u)
                    ? Value::matrix(0u, 0u, ValueType::LOGICAL, mr)
                    : applyCharPredScalar(strings::elemRef(el, 0u), el.dims(), false, pred, mr);
            } else {
                throw Error("isstrprop: cell array elements must be character vectors or string scalars",
                            0, 0, "isstrprop", "", "numkit:isstrprop:badCellElem");
            }
        }
        return out;
    }
    if (s.isString()) {
        if (s.numel() == 1u && !forceCell) {
            return strings::isMissing(s, 0u)
                ? Value::matrix(0u, 0u, ValueType::LOGICAL, mr)
                : applyCharPredScalar(strings::elemRef(s, 0u), s.dims(), false, pred, mr);
        }
        Value out = detail::cellForDims(s.dims(), mr);
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            cells::atMut(out, i) = strings::isMissing(s, i)
                ? Value::matrix(0u, 0u, ValueType::LOGICAL, mr)
                : applyCharPredScalar(strings::elemRef(s, i), s.dims(), false, pred, mr);
        }
        return out;
    }
    if (s.isChar()) {
        Value res = applyCharPredScalar(s.asStringRef(), s.dims(), true, pred, mr);
        return forceCell ? wrapInCell1x1(keel::move(res), mr) : res;
    }
    if (s.isNumeric() || s.isLogical()) {
        Value res = applyNumericCharPred(s, pred, mr);
        return forceCell ? wrapInCell1x1(keel::move(res), mr) : res;
    }
    throw Error("isstrprop: unsupported input class",
                0, 0, "isstrprop", "", "numkit:isstrprop:type");
}

Value isstrprop(const Value &s, const Value &category, keel::Allocator *mr)
{
    return isstrprop(s, category, keel::ArrayRef<Value>(), mr);
}

Value isstrprop(const Value &s, keel::StringRef category, keel::Allocator *mr)
{
    return isstrprop(s, Value::fromString(category, mr), keel::ArrayRef<Value>(), mr);
}

Value isstringscalar(const Value &x, keel::Allocator *mr)
{
    return Value::logicalScalar(x.isString() && x.numel() == 1u, mr);
}

Value validatestring(const Value &str, const Value &valid, keel::Allocator *mr)
{
    const keel::StringRef sRef = str.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::StringRef> cands(scratch.allocator());
    if (valid.isCell() || valid.isString()) {
        keel::for_each(cells::items(valid), [&](const Value &e) {
            cands.push_back(e.asStringRef());
        });
    } else if (valid.isChar()) {
        cands.push_back(valid.asStringRef());
    } else {
        throw Error("validatestring: second argument must be a cell array of "
                    "char vectors or a string array",
                    0, 0, "validatestring", "", "numkit:validatestring:badList");
    }

    keel::usize exactHit = keel::kInvalidIndex;
    for (keel::usize i = 0u; i < cands.size(); ++i) {
        if (cands[i].equals_ignore_ascii_case(sRef)) {
            exactHit = i;
            break;
        }
    }
    auto wrapMatch = [&](keel::StringRef r) {
        return valid.isString() ? strings::scalar(r, mr) : Value::fromString(r, mr);
    };
    if (exactHit != keel::kInvalidIndex) {
        return wrapMatch(cands[exactHit]);
    }

    keel::Array<keel::StringRef> pre(scratch.allocator());
    keel::for_each(cands, [&](keel::StringRef c) {
        if (c.size() >= sRef.size() && c.substr(0u, sRef.size()).equals_ignore_ascii_case(sRef)) {
            pre.push_back(c);
        }
    });
    if (pre.empty()) {
        throw Error(keel::format("validatestring: '{}' did not match any valid string", sRef),
                    0, 0, "validatestring", "", "numkit:validatestring:unrecognized");
    }
    if (pre.size() == 1u) {
        return wrapMatch(pre[0]);
    }

    keel::StringRef shortest = pre[0];
    keel::for_each(pre, [&](keel::StringRef p) {
        if (p.size() < shortest.size()) {
            shortest = p;
        }
    });
    const bool prefixOfAll = keel::all_of(pre, [&](keel::StringRef p) {
        return p.size() >= shortest.size() &&
               p.substr(0u, shortest.size()).equals_ignore_ascii_case(shortest);
    });
    if (prefixOfAll) {
        return wrapMatch(shortest);
    }
    throw Error(keel::format("validatestring: '{}' matches multiple valid strings", sRef),
                0, 0, "validatestring", "", "numkit:validatestring:ambiguous");
}

Value validatestring(const Value &str, const Value &validStrings,
                     keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    argcheck::checkNargin(2u + opts.size(), 2u, 5u, "validatestring");
    return validatestring(str, validStrings, mr);
}

} // namespace numkit::str
