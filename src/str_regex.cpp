// src/str_regex.cpp
//
// Regular expression matching, splitting, and search backed by keel::regex::Regex.

#include "str_internal.hpp"
#include "str_regex_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/regex/regex.h>
#include <keel/string.h>

#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>
#include <numkit/value/struct_ops.hpp>

namespace numkit::str {

namespace {

Value rowTextOfRefs(const keel::StringRef *v, keel::usize n, bool asString, keel::Allocator *mr)
{
    if (asString) {
        if (n == 0u)
            return strings::array(0u, 0u, mr);
        auto out = strings::array(1u, n, mr);
        for (keel::usize i = 0u; i < n; ++i)
            strings::elemSet(out, i, v[i]);
        return out;
    }
    if (n == 0u)
        return cells::create(0u, 0u, mr);
    auto out = cells::create(1u, n, mr);
    for (keel::usize i = 0u; i < n; ++i)
        cells::atMut(out, i) = detail::charOrEmpty0(v[i], mr);
    return out;
}

keel::StringRef captureSpanRef(keel::StringRef text,
                               keel::ArrayRef<keel::regex::CaptureSpan> caps,
                               keel::usize groupIdx)
{
    if (groupIdx >= caps.size() || !caps[groupIdx].matched)
        return keel::StringRef("", 0u);
    const auto &sp = caps[groupIdx];
    return text.substr(sp.start, sp.length());
}

Value buildTokenExtentsMatrix(const keel::regex::RegexMatch &m, keel::Allocator *mr)
{
    const keel::usize ng = (m.captures.size() > 1u) ? (m.captures.size() - 1u) : 1u;
    auto te = Value::matrix(ng, 2u, ValueType::DOUBLE, mr);
    keel::f64 *td = te.dataMut<keel::f64>();
    for (keel::usize g = 0u; g < ng; ++g) {
        const auto &sub = (m.captures.size() > 1u) ? m.captures[g + 1u] : m.full;
        if (sub.matched) {
            td[0u * ng + g] = keel::as<keel::f64>(sub.start + 1u);
            td[1u * ng + g] = keel::as<keel::f64>(sub.end);
        } else {
            td[0u * ng + g] = 1.0;
            td[1u * ng + g] = 0.0;
        }
    }
    return te;
}

Value regexpScalarAll(keel::StringRef text,
                      bool asString,
                      const keel::regex::Regex &re,
                      keel::StringRef option,
                      keel::Allocator *salloc,
                      keel::Allocator *mr)
{
    if (option.equals_ignore_ascii_case("split")) {
        const keel::Array<keel::StringRef> parts = re.split(text, false, salloc);
        return rowTextOfRefs(parts.data(), parts.size(), asString, mr);
    }

    const keel::Array<keel::regex::RegexMatch> matches = re.find_all(text, salloc);

    if (option.equals_ignore_ascii_case("names")) {
        const auto named = re.named_groups();
        if (matches.empty()) {
            Value out = structs::createArray(0u, 0u, mr);
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                structs::setFieldAll(out, nm.name.as_ref(), Value::Empty);
            });
            return out;
        }
        if (matches.size() == 1u) {
            Value out = structs::create(mr);
            const auto caps = matches[0].captures.as_ref();
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                structs::setFieldAll(out, nm.name.as_ref(),
                                detail::textScalarOut(captureSpanRef(text, caps, nm.group_index), asString, mr));
            });
            return out;
        }
        Value out = structs::createArray(1u, matches.size(), mr);
        for (keel::usize i = 0u; i < matches.size(); ++i) {
            const auto caps = matches[i].captures.as_ref();
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                structs::setField(out, i, nm.name.as_ref(),
                             detail::textScalarOut(captureSpanRef(text, caps, nm.group_index), asString, mr));
            });
        }
        return out;
    }

    if (option.equals_ignore_ascii_case("match")) {
        keel::Array<keel::StringRef> items(salloc);
        items.reserve(matches.size());
        keel::for_each(matches, [&](const keel::regex::RegexMatch &m) {
            items.push_back(text.substr(m.full.start, m.full.length()));
        });
        return rowTextOfRefs(items.data(), items.size(), asString, mr);
    }

    if (option.equals_ignore_ascii_case("tokens")) {
        if (matches.empty())
            return cells::create(0u, 0u, mr);
        auto out = cells::create(1u, matches.size(), mr);
        for (keel::usize i = 0u; i < matches.size(); ++i) {
            const auto caps = matches[i].captures.as_ref();
            const keel::usize ngrp = (caps.size() > 1u) ? (caps.size() - 1u) : 0u;
            if (asString) {
                auto inner = strings::array(1u, ngrp, mr);
                for (keel::usize g = 0u; g < ngrp; ++g)
                    strings::elemSet(inner, g, captureSpanRef(text, caps, g + 1u));
                cells::atMut(out, i) = keel::move(inner);
            } else {
                auto inner = cells::create(1u, ngrp, mr);
                for (keel::usize g = 0u; g < ngrp; ++g)
                    cells::atMut(inner, g) = detail::charOrEmpty0(captureSpanRef(text, caps, g + 1u), mr);
                cells::atMut(out, i) = keel::move(inner);
            }
        }
        return out;
    }

    if (option.equals_ignore_ascii_case("end")) {
        if (matches.empty())
            return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
        keel::Array<keel::f64> idx(salloc);
        idx.reserve(matches.size());
        keel::for_each(matches, [&](const keel::regex::RegexMatch &m) {
            idx.push_back(keel::as<keel::f64>(m.full.end));
        });
        return fromRow(idx.as_ref(), mr);
    }

    if (option.equals_ignore_ascii_case("tokenextents")) {
        if (matches.empty())
            return cells::create(0u, 0u, mr);
        auto out = cells::create(1u, matches.size(), mr);
        for (keel::usize i = 0u; i < matches.size(); ++i)
            cells::atMut(out, i) = buildTokenExtentsMatrix(matches[i], mr);
        return out;
    }

    if (matches.empty())
        return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
    keel::Array<keel::f64> idx(salloc);
    idx.reserve(matches.size());
    keel::for_each(matches, [&](const keel::regex::RegexMatch &m) {
        idx.push_back(keel::as<keel::f64>(m.full.start + 1u));
    });
    return fromRow(idx.as_ref(), mr);
}

Value regexpScalarOnce(keel::StringRef text,
                       bool asString,
                       const keel::regex::Regex &re,
                       keel::StringRef option,
                       keel::Allocator *salloc,
                       keel::Allocator *mr)
{
    if (option.equals_ignore_ascii_case("split")) {
        const keel::Array<keel::StringRef> parts = re.split(text, true, salloc);
        return rowTextOfRefs(parts.data(), parts.size(), asString, mr);
    }

    const keel::Optional<keel::regex::RegexMatch> matchOpt = re.find(text, 0u, salloc);
    const bool has = matchOpt.has_value();

    if (option.equals_ignore_ascii_case("match")) {
        if (!has && asString) {
            Value m = strings::scalar("", mr);
            strings::setMissing(m, 0u);
            return m;
        }
        return detail::textScalarOut(
            has ? text.substr(matchOpt->full.start, matchOpt->full.length()) : keel::StringRef("", 0u),
            asString, mr);
    }

    if (option.equals_ignore_ascii_case("tokens")) {
        if (!has)
            return asString ? strings::array(0u, 0u, mr) : cells::create(0u, 0u, mr);
        const auto caps = matchOpt->captures.as_ref();
        const keel::usize ngrp = (caps.size() > 1u) ? (caps.size() - 1u) : 0u;
        if (asString) {
            auto out = strings::array(1u, ngrp, mr);
            for (keel::usize g = 0u; g < ngrp; ++g)
                strings::elemSet(out, g, captureSpanRef(text, caps, g + 1u));
            return out;
        }
        auto out = cells::create(1u, ngrp, mr);
        for (keel::usize g = 0u; g < ngrp; ++g)
            cells::atMut(out, g) = detail::charOrEmpty0(captureSpanRef(text, caps, g + 1u), mr);
        return out;
    }

    if (option.equals_ignore_ascii_case("names")) {
        const auto named = re.named_groups();
        if (!has) {
            Value out = structs::createArray(0u, 0u, mr);
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                structs::setFieldAll(out, nm.name.as_ref(), Value::Empty);
            });
            return out;
        }
        Value out = structs::create(mr);
        const auto caps = matchOpt->captures.as_ref();
        keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
            structs::setFieldAll(out, nm.name.as_ref(),
                            detail::textScalarOut(captureSpanRef(text, caps, nm.group_index), asString, mr));
        });
        return out;
    }

    if (option.equals_ignore_ascii_case("tokenextents")) {
        if (!has) return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
        return buildTokenExtentsMatrix(*matchOpt, mr);
    }

    if (option.equals_ignore_ascii_case("end")) {
        if (!has) return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
        return Value::scalar(keel::as<keel::f64>(matchOpt->full.end), mr);
    }

    if (!has) return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
    return Value::scalar(keel::as<keel::f64>(matchOpt->full.start + 1u), mr);
}

bool isContainerArg(const Value &v) noexcept
{
    return v.isCell() || (v.isString() && v.numel() != 1u);
}

keel::StringRef extractElemText(const Value &v, keel::usize idx, bool &isStrElem,
                                keel::String &tmpBuf, keel::StringRef fn, keel::Allocator *salloc)
{
    if (v.isCell()) {
        const Value &el = cells::at(v, idx);
        if (!el.isText())
            throw Error(keel::format("{}: s and pat must be strings", fn), 0, 0, fn, "", keel::format("numkit:{}:badArg", fn));
        isStrElem = el.isString();
        tmpBuf = el.toString(salloc);
        return tmpBuf.as_ref();
    }
    if (v.isString()) {
        isStrElem = true;
        if (strings::isMissing(v, idx)) {
            tmpBuf = keel::String(salloc);
            return {};
        }
        return strings::elemRef(v, idx);
    }
    if (!v.isText())
        throw Error(keel::format("{}: s and pat must be strings", fn), 0, 0, fn, "", keel::format("numkit:{}:badArg", fn));
    isStrElem = false;
    tmpBuf = v.toString(salloc);
    return tmpBuf.as_ref();
}

void regexpDispatch(const Value &s, const Value &pat, keel::ArrayRef<Value> opts,
                    keel::MutArrayRef<Value> outs, bool ignoreCaseDefault, keel::StringRef fn,
                    keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();

    detail::MatlabRegexConfig cfg(salloc);
    detail::parseMatlabRegexOptions(opts, ignoreCaseDefault, false, fn, salloc, cfg);

    static constexpr keel::StringRef kOrder[] = {
        "start", "end", "tokenExtents", "match", "tokens", "names", "split"
    };
    keel::SmallArray<keel::StringRef, 8> keys;
    if (!cfg.outKeys.empty()) {
        if (outs.size() > cfg.outKeys.size())
            throw Error("Too many output arguments.", 0, 0, fn, "", keel::format("numkit:{}:nargout", fn));
        for (keel::usize i = 0u; i < cfg.outKeys.size(); ++i)
            keys.push_back(cfg.outKeys[i].as_ref());
    } else {
        if (outs.size() > 7u)
            throw Error("Too many output arguments.", 0, 0, fn, "", keel::format("numkit:{}:nargout", fn));
        for (const keel::StringRef k : kOrder)
            keys.push_back(k);
    }
    const keel::usize k = outs.empty() ? 1u : keel::min<keel::usize>(outs.size(), keys.size());

    const bool sCont = isContainerArg(s);
    const bool pCont = isContainerArg(pat);
    if (!s.isText() && !s.isCell())
        throw Error(keel::format("{}: s and pat must be strings", fn), 0, 0, fn, "", keel::format("numkit:{}:badArg", fn));
    if (!pat.isText() && !pat.isCell())
        throw Error(keel::format("{}: s and pat must be strings", fn), 0, 0, fn, "", keel::format("numkit:{}:badArg", fn));

    const bool wrapCell = cfg.forceCellOutput || sCont || pCont;
    if (!wrapCell) {
        keel::String sBuf(salloc), pBuf(salloc);
        bool sIsStr = false, pIsStr = false;
        const keel::StringRef text = extractElemText(s, 0u, sIsStr, sBuf, fn, salloc);
        const keel::StringRef patRef = extractElemText(pat, 0u, pIsStr, pBuf, fn, salloc);
        const keel::regex::Regex re = detail::compileMatlabRegex(patRef, cfg.reOpts, fn, salloc);
        for (keel::usize i = 0u; i < k; ++i) {
            if (!outs.empty()) {
                outs[i] = cfg.repOpts.once
                    ? regexpScalarOnce(text, sIsStr, re, keys[i], salloc, mr)
                    : regexpScalarAll(text, sIsStr, re, keys[i], salloc, mr);
            }
        }
        return;
    }

    const Dims outDims = sCont ? (pCont ? s.dims() : s.dims()) : (pCont ? pat.dims() : Dims(1u, 1u));
    if (sCont && pCont && (s.dims().rows() != pat.dims().rows() || s.dims().cols() != pat.dims().cols())) {
        throw Error(keel::format("{}: cell and string arrays must be the same size or scalar", fn),
                    0, 0, fn, "", keel::format("numkit:{}:dimMismatch", fn));
    }
    const keel::usize nElem = sCont ? s.numel() : (pCont ? pat.numel() : 1u);
    const keel::usize rows = outDims.rows();
    const keel::usize cols = outDims.cols();

    for (keel::usize oi = 0u; oi < k; ++oi) {
        if (!outs.empty())
            outs[oi] = cells::create(rows, cols, mr);
    }
    for (keel::usize ei = 0u; ei < nElem; ++ei) {
        keel::String sBuf(salloc), pBuf(salloc);
        bool sIsStr = false, pIsStr = false;
        const keel::StringRef text = extractElemText(s, sCont ? ei : 0u, sIsStr, sBuf, fn, salloc);
        const keel::StringRef patRef = extractElemText(pat, pCont ? ei : 0u, pIsStr, pBuf, fn, salloc);
        const keel::regex::Regex re = detail::compileMatlabRegex(patRef, cfg.reOpts, fn, salloc);
        for (keel::usize oi = 0u; oi < k; ++oi) {
            if (!outs.empty()) {
                cells::atMut(outs[oi], ei) = cfg.repOpts.once
                    ? regexpScalarOnce(text, sIsStr, re, keys[oi], salloc, mr)
                    : regexpScalarAll(text, sIsStr, re, keys[oi], salloc, mr);
            }
        }
    }
}

} // namespace

Value regexpFind(const Value &s, const Value &pat, keel::StringRef option,
                 bool ignoreCase, keel::Allocator *mr)
{
    if (!s.isText() || !pat.isText()) {
        throw Error("regexp: s and pat must be strings",
                    0, 0, "regexp", "", "numkit:regexp:badArg");
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();
    detail::MatlabRegexConfig cfg(salloc);
    cfg.reOpts.ignore_case = ignoreCase;
    const keel::String patOwned = pat.toString(salloc);
    const keel::String textOwned = s.toString(salloc);
    const keel::regex::Regex re = detail::compileMatlabRegex(patOwned.as_ref(), cfg.reOpts, "regexp", salloc);
    return regexpScalarAll(textOwned.as_ref(), s.isString(), re, option, salloc, mr);
}

Value regexpFindOnce(const Value &s, const Value &pat, keel::StringRef option,
                     bool ignoreCase, keel::Allocator *mr)
{
    if (!s.isText() || !pat.isText()) {
        throw Error("regexp: s and pat must be strings",
                    0, 0, "regexp", "", "numkit:regexp:badArg");
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();
    detail::MatlabRegexConfig cfg(salloc);
    cfg.reOpts.ignore_case = ignoreCase;
    const keel::String patOwned = pat.toString(salloc);
    const keel::String textOwned = s.toString(salloc);
    const keel::regex::Regex re = detail::compileMatlabRegex(patOwned.as_ref(), cfg.reOpts, "regexp", salloc);
    return regexpScalarOnce(textOwned.as_ref(), s.isString(), re, option, salloc, mr);
}

void regexp(const Value &str, const Value &pat, keel::ArrayRef<Value> opts,
            keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    regexpDispatch(str, pat, opts, outs, false, "regexp", mr);
}

void regexpi(const Value &str, const Value &pat, keel::ArrayRef<Value> opts,
             keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    regexpDispatch(str, pat, opts, outs, true, "regexpi", mr);
}

bool regexSearch(keel::StringRef text, keel::StringRef pattern, bool ignoreCase, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::regex::RegexOptions opts;
    opts.ignore_case = ignoreCase;
    opts.dot_all = true;
    opts.no_empty_match = true;
    const keel::regex::Regex re = detail::compileMatlabRegex(pattern, opts, "regexp", scratch.allocator());
    return re.is_match(text);
}

} // namespace numkit::str
