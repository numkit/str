// src/str_regex.cpp
//
// Regular expression matching, splitting, replacement, and pattern translation
// backed by keel::regex::Regex.

#include "str_internal.hpp"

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

namespace numkit::str {

namespace {

keel::regex::Regex compileRegex(keel::StringRef pat, bool ignoreCase, keel::Allocator *alloc)
{
    keel::regex::RegexOptions opts;
    opts.ignore_case = ignoreCase;
    auto res = keel::regex::Regex::compile(pat, opts, alloc);
    if (res.is_err()) {
        throw Error(keel::format("regex: invalid pattern — {}",
                                 keel::regex::error_message(res.error().code)),
                    0, 0, "regexp", "", "numkit:regexp:badPattern");
    }
    return keel::move(res.value());
}

Value rowCellOfStrings(const keel::StringRef *v, keel::usize n, keel::Allocator *mr)
{
    auto out = Value::cell(1u, n, mr);
    for (keel::usize i = 0u; i < n; ++i) {
        out.cellAt(i) = v[i].empty()
            ? Value::matrix(0u, 0u, ValueType::CHAR, mr)
            : Value::fromString(v[i], mr);
    }
    return out;
}

keel::StringRef captureSpanRef(keel::StringRef text,
                               keel::ArrayRef<keel::regex::CaptureSpan> caps,
                               keel::usize groupIdx)
{
    if (groupIdx >= caps.size() || !caps[groupIdx].matched) {
        return keel::StringRef("", 0u);
    }
    const auto &sp = caps[groupIdx];
    return text.substr(sp.start, sp.length());
}

Value buildTokenExtentsMatrix(const keel::regex::RegexMatch &m, keel::Allocator *mr)
{
    const keel::usize ng = (m.captures.size() > 1u) ? (m.captures.size() - 1u) : 1u;
    auto te = Value::matrix(ng, 2u, ValueType::DOUBLE, mr);
    keel::f64 *td = te.doubleDataMut();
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

keel::String regexrepOne(keel::StringRef text, keel::StringRef pat,
                         keel::StringRef rep, bool ignoreCase, bool once,
                         keel::Allocator *alloc)
{
    const keel::regex::Regex re = compileRegex(pat, ignoreCase, alloc);
    return re.replace(text, rep, once, alloc);
}

keel::String regexrepSeq(keel::StringRef text0,
                         keel::ArrayRef<keel::String> pats,
                         keel::ArrayRef<keel::String> reps,
                         bool ignoreCase, bool once,
                         keel::Allocator *alloc)
{
    keel::String text = keel::String::from(text0, alloc);
    for (keel::usize i = 0u; i < pats.size(); ++i) {
        const keel::StringRef rep = (reps.size() == 1u) ? reps[0].as_ref() : reps[i].as_ref();
        text = regexrepOne(text.as_ref(), pats[i].as_ref(), rep, ignoreCase, once, alloc);
    }
    return text;
}

void regexpDispatch(const Value &s, const Value &pat, keel::ArrayRef<Value> opts,
                    keel::MutArrayRef<Value> outs, bool ignoreCase, const char *fn,
                    keel::Allocator *mr)
{
    keel::SmallArray<keel::StringRef, 8> outOpts;
    bool once = false;
    keel::for_each(opts, [&](const Value &arg) {
        if (!arg.isText()) {
            throw Error(keel::format("{}: option must be a string", fn),
                        0, 0, fn, "", keel::format("numkit:{}:badOption", fn));
        }
        const keel::StringRef o = arg.asStringRef();
        if (o.equals_ignore_ascii_case("once")) {
            once = true;
            return;
        }
        outOpts.push_back(o);
    });
    if (!outOpts.empty()) {
        if (outs.size() > outOpts.size()) {
            throw Error("Too many output arguments.", 0, 0, fn, "", keel::format("numkit:{}:nargout", fn));
        }
        const keel::usize k = outs.empty() ? 1u : keel::min<keel::usize>(outs.size(), outOpts.size());
        for (keel::usize i = 0u; i < k; ++i) {
            if (!outs.empty()) {
                outs[i] = once ? regexpFindOnce(s, pat, outOpts[i], ignoreCase, mr)
                               : regexpFind(s, pat, outOpts[i], ignoreCase, mr);
            }
        }
        return;
    }
    static constexpr const char *kOrder[] = {
        "start", "end", "tokenExtents", "match", "tokens", "names", "split"
    };
    if (outs.size() > 7u) {
        throw Error("Too many output arguments.", 0, 0, fn, "", keel::format("numkit:{}:nargout", fn));
    }
    const keel::usize k = outs.empty() ? 1u : keel::min<keel::usize>(outs.size(), 7u);
    for (keel::usize i = 0u; i < k; ++i) {
        if (!outs.empty()) {
            outs[i] = once ? regexpFindOnce(s, pat, kOrder[i], ignoreCase, mr)
                           : regexpFind(s, pat, kOrder[i], ignoreCase, mr);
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

    const keel::String textOwned = s.toString(salloc);
    const keel::StringRef text = textOwned.as_ref();
    const keel::String patOwned = pat.toString(salloc);
    const keel::regex::Regex re = compileRegex(patOwned.as_ref(), ignoreCase, salloc);

    if (option.equals_ignore_ascii_case("split")) {
        const keel::Array<keel::StringRef> parts = re.split(text, false, salloc);
        return rowCellOfStrings(parts.data(), parts.size(), mr);
    }

    const keel::Array<keel::regex::RegexMatch> matches = re.find_all(text, salloc);

    if (option.equals_ignore_ascii_case("names")) {
        const auto named = re.named_groups();
        if (matches.empty()) {
            Value out = Value::structArray(0u, 0u, mr);
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                out.setFieldAll(nm.name.as_ref(), Value::Empty);
            });
            return out;
        }
        if (matches.size() == 1u) {
            Value out = Value::structure(mr);
            const auto caps = matches[0].captures.as_ref();
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                out.setFieldAll(nm.name.as_ref(),
                                Value::fromString(captureSpanRef(text, caps, nm.group_index), mr));
            });
            return out;
        }
        Value out = Value::structArray(1u, matches.size(), mr);
        for (keel::usize i = 0u; i < matches.size(); ++i) {
            const auto caps = matches[i].captures.as_ref();
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                out.setField(i, nm.name.as_ref(),
                             Value::fromString(captureSpanRef(text, caps, nm.group_index), mr));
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
        return rowCellOfStrings(items.data(), items.size(), mr);
    }

    if (option.equals_ignore_ascii_case("tokens")) {
        auto out = Value::cell(1u, matches.size(), mr);
        for (keel::usize i = 0u; i < matches.size(); ++i) {
            const auto caps = matches[i].captures.as_ref();
            const keel::usize ngrp = (caps.size() > 1u) ? (caps.size() - 1u) : 0u;
            auto inner = Value::cell(1u, ngrp, mr);
            for (keel::usize g = 0u; g < ngrp; ++g) {
                inner.cellAt(g) = Value::fromString(captureSpanRef(text, caps, g + 1u), mr);
            }
            out.cellAt(i) = keel::move(inner);
        }
        return out;
    }

    if (option.equals_ignore_ascii_case("end")) {
        keel::Array<keel::f64> idx(salloc);
        idx.reserve(matches.size());
        keel::for_each(matches, [&](const keel::regex::RegexMatch &m) {
            idx.push_back(keel::as<keel::f64>(m.full.end));
        });
        return Value::fromRow(idx.as_ref(), mr);
    }

    if (option.equals_ignore_ascii_case("tokenextents")) {
        auto out = Value::cell(1u, matches.size(), mr);
        for (keel::usize i = 0u; i < matches.size(); ++i) {
            out.cellAt(i) = buildTokenExtentsMatrix(matches[i], mr);
        }
        return out;
    }

    if (!option.empty() && !option.equals_ignore_ascii_case("start")) {
        throw Error(keel::format("regexp: unknown option '{}' (supported: 'start' / 'end' / 'tokenExtents' / "
                                 "'match' / 'tokens' / 'names' / 'split')", option),
                    0, 0, "regexp", "", "numkit:regexp:badOption");
    }

    keel::Array<keel::f64> idx(salloc);
    idx.reserve(matches.size());
    keel::for_each(matches, [&](const keel::regex::RegexMatch &m) {
        idx.push_back(keel::as<keel::f64>(m.full.start + 1u));
    });
    return Value::fromRow(idx.as_ref(), mr);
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

    const keel::String textOwned = s.toString(salloc);
    const keel::StringRef text = textOwned.as_ref();
    const keel::String patOwned = pat.toString(salloc);
    const keel::regex::Regex re = compileRegex(patOwned.as_ref(), ignoreCase, salloc);

    if (option.equals_ignore_ascii_case("split")) {
        const keel::Array<keel::StringRef> parts = re.split(text, true, salloc);
        return rowCellOfStrings(parts.data(), parts.size(), mr);
    }

    const keel::Optional<keel::regex::RegexMatch> matchOpt = re.find(text, 0u, salloc);
    const bool has = matchOpt.has_value();

    if (option.equals_ignore_ascii_case("match")) {
        return Value::fromString(
            has ? text.substr(matchOpt->full.start, matchOpt->full.length()) : keel::StringRef("", 0u),
            mr);
    }

    if (option.equals_ignore_ascii_case("tokens")) {
        if (!has) return Value::cell(0u, 0u, mr);
        const auto caps = matchOpt->captures.as_ref();
        const keel::usize ngrp = (caps.size() > 1u) ? (caps.size() - 1u) : 0u;
        auto out = Value::cell(1u, ngrp, mr);
        for (keel::usize g = 0u; g < ngrp; ++g) {
            out.cellAt(g) = Value::fromString(captureSpanRef(text, caps, g + 1u), mr);
        }
        return out;
    }

    if (option.equals_ignore_ascii_case("names")) {
        const auto named = re.named_groups();
        if (!has) {
            Value out = Value::structArray(0u, 0u, mr);
            keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
                out.setFieldAll(nm.name.as_ref(), Value::Empty);
            });
            return out;
        }
        Value out = Value::structure(mr);
        const auto caps = matchOpt->captures.as_ref();
        keel::for_each(named, [&](const keel::regex::NamedGroup &nm) {
            out.setFieldAll(nm.name.as_ref(),
                            Value::fromString(captureSpanRef(text, caps, nm.group_index), mr));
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

    if (!option.empty() && !option.equals_ignore_ascii_case("start")) {
        throw Error(keel::format("regexp: unknown option '{}' (supported: 'start' / 'end' / 'tokenExtents' / "
                                 "'match' / 'tokens' / 'names' / 'split')", option),
                    0, 0, "regexp", "", "numkit:regexp:badOption");
    }

    if (!has) return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
    return Value::scalar(keel::as<keel::f64>(matchOpt->full.start + 1u), mr);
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

Value regexprep(const Value &s, const Value &pat, const Value &rep,
                bool ignoreCase, bool once, keel::Allocator *mr)
{
    auto isStrLike = [](const Value &v) { return v.isText() || v.isCell(); };
    if (!isStrLike(s) || !isStrLike(pat) || !isStrLike(rep)) {
        throw Error("regexprep: s, pat, rep must be strings or cell arrays of strings",
                    0, 0, "regexprep", "", "numkit:regexprep:badArg");
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();
    keel::Array<keel::String> pats(salloc);
    keel::Array<keel::String> reps(salloc);
    auto collect = [salloc](const Value &v, keel::Array<keel::String> &out) {
        if (v.isCell()) {
            for (keel::usize i = 0u; i < v.numel(); ++i) {
                const auto sv = v.cellAt(i).toString(salloc);
                out.emplace_back(sv.as_ref(), salloc);
            }
        } else {
            const auto sv = v.toString(salloc);
            out.emplace_back(sv.as_ref(), salloc);
        }
    };
    collect(pat, pats);
    collect(rep, reps);
    if (reps.size() != 1u && reps.size() != pats.size()) {
        throw Error("regexprep: Multiple replace strings and patterns given "
                    "must have the same quantity.",
                    0, 0, "regexprep", "", "numkit:regexprep:repCount");
    }

    if (s.isString()) {
        const Dims &sd = s.dims();
        Value out = (sd.ndim() >= 4)
            ? [&]() {
                keel::usize buf[Dims::kMaxRank];
                for (keel::i32 i = 0; i < sd.ndim(); ++i) buf[i] = sd.dim(i);
                return Value::stringArrayND(buf, sd.ndim(), mr);
              }()
            : (sd.ndim() == 3 ? Value::stringArray3D(sd.rows(), sd.cols(), sd.pages(), mr)
                              : Value::stringArray(sd.rows(), sd.cols(), mr));
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            if (s.stringIsMissing(i)) {
                out.stringSetMissing(i);
            } else {
                out.stringElemSet(i,
                    regexrepSeq(s.stringElemRef(i), pats.as_ref(), reps.as_ref(), ignoreCase, once, salloc));
            }
        }
        return out;
    }
    if (s.isCell()) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        auto out = Value::cell(r, c, mr);
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            out.cellAt(i) = Value::fromString(
                regexrepSeq(s.cellAt(i).toString(salloc), pats.as_ref(), reps.as_ref(),
                            ignoreCase, once, salloc),
                mr);
        }
        return out;
    }
    return Value::fromString(
        regexrepSeq(s.toString(salloc), pats.as_ref(), reps.as_ref(), ignoreCase, once, salloc),
        mr);
}

Value regexprep(const Value &str, const Value &pat, const Value &rep,
                keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    bool ignoreCase = false;
    bool once = false;
    keel::for_each(opts, [&](const Value &arg) {
        if (arg.isText()) {
            const keel::StringRef o = arg.asStringRef();
            if (o.equals_ignore_ascii_case("ignorecase")) ignoreCase = true;
            else if (o.equals_ignore_ascii_case("once")) once = true;
        }
    });
    return regexprep(str, pat, rep, ignoreCase, once, mr);
}

Value regexptranslate(keel::StringRef op, keel::StringRef s, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    if (op == "escape") {
        return Value::fromString(keel::regex::escape(s, scratch.allocator()), mr);
    }
    if (op == "wildcard") {
        return Value::fromString(keel::regex::wildcard_to_regex(s, scratch.allocator()), mr);
    }
    throw Error(keel::format("regexptranslate: unsupported op '{}' (supported: 'escape', 'wildcard')", op),
                0, 0, "regexptranslate", "", "numkit:regexptranslate:badOp");
}

Value regexptranslate(keel::StringRef op, const Value &str, keel::Allocator *mr)
{
    return regexptranslate(op, str.toString(), mr);
}

Value regexptranslate(const Value &op, const Value &str, const Value &opt3, keel::Allocator *mr)
{
    keel::unused(opt3);
    if (!op.isText()) {
        throw Error("regexptranslate: op must be a char or string",
                    0, 0, "regexptranslate", "", "numkit:regexptranslate:badOp");
    }
    if (!str.isText()) {
        throw Error("regexptranslate: str must be a char or string",
                    0, 0, "regexptranslate", "", "numkit:regexptranslate:badStr");
    }
    return regexptranslate(op.toString(), str.toString(), mr);
}

void regexValidate(keel::StringRef pattern, bool ignoreCase, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::discard(compileRegex(pattern, ignoreCase, scratch.allocator()));
}

bool regexSearch(keel::StringRef text, keel::StringRef pattern, bool ignoreCase, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::regex::Regex re = compileRegex(pattern, ignoreCase, scratch.allocator());
    return re.is_match(text);
}

} // namespace numkit::str
