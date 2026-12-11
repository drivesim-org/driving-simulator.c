/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Modular TheoryExamPack Loader & Official StVO/FeV Exam Engine */

#include "exam/exam_pack.h"

#define JSMN_STATIC
#include "jsmn/jsmn.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- JSON parsing & UTF-8 unescape helpers ---------------- */

static bool tok_eq(const char *json, const jsmntok_t *tok, const char *lit) {
    size_t lit_len = strlen(lit);
    return tok->type == JSMN_STRING &&
           (size_t)(tok->end - tok->start) == lit_len &&
           memcmp(json + tok->start, lit, lit_len) == 0;
}

static int skip_tok(const jsmntok_t *toks, int ntoks, int idx) {
    if (idx >= ntoks) return ntoks;
    if (toks[idx].type == JSMN_OBJECT) {
        int pairs = toks[idx].size;
        int cur = idx + 1;
        for (int i = 0; i < pairs && cur < ntoks; ++i) {
            cur = skip_tok(toks, ntoks, cur);
            cur = skip_tok(toks, ntoks, cur);
        }
        return cur;
    }
    if (toks[idx].type == JSMN_ARRAY) {
        int elems = toks[idx].size;
        int cur = idx + 1;
        for (int i = 0; i < elems && cur < ntoks; ++i) {
            cur = skip_tok(toks, ntoks, cur);
        }
        return cur;
    }
    return idx + 1;
}

static long tok_long(const char *json, const jsmntok_t *tok) {
    char buf[48];
    size_t n = (size_t)(tok->end - tok->start);
    if (n >= sizeof(buf)) n = sizeof(buf) - 1U;
    memcpy(buf, json + tok->start, n);
    buf[n] = '\0';
    return strtol(buf, nullptr, 10);
}

static bool tok_bool(const char *json, const jsmntok_t *tok) {
    return (tok->end - tok->start) >= 4 && memcmp(json + tok->start, "true", 4) == 0;
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static uint32_t parse_hex4(const char *p) {
    int a = hex_val(p[0]);
    int b = hex_val(p[1]);
    int c = hex_val(p[2]);
    int d = hex_val(p[3]);
    if (a < 0 || b < 0 || c < 0 || d < 0) return 0U;
    return (uint32_t)((a << 12) | (b << 8) | (c << 4) | d);
}

static size_t encode_utf8(uint32_t cp, char *dst, size_t cap) {
    if (cp <= 0x7FU) {
        if (cap < 1U) return 0U;
        dst[0] = (char)cp;
        return 1U;
    }
    if (cp <= 0x7FFU) {
        if (cap < 2U) return 0U;
        dst[0] = (char)(0xC0U | (cp >> 6));
        dst[1] = (char)(0x80U | (cp & 0x3FU));
        return 2U;
    }
    if (cp <= 0xFFFFU) {
        if (cap < 3U) return 0U;
        dst[0] = (char)(0xE0U | (cp >> 12));
        dst[1] = (char)(0x80U | ((cp >> 6) & 0x3FU));
        dst[2] = (char)(0x80U | (cp & 0x3FU));
        return 3U;
    }
    if (cp <= 0x10FFFFU) {
        if (cap < 4U) return 0U;
        dst[0] = (char)(0xF0U | (cp >> 18));
        dst[1] = (char)(0x80U | ((cp >> 12) & 0x3FU));
        dst[2] = (char)(0x80U | ((cp >> 6) & 0x3FU));
        dst[3] = (char)(0x80U | (cp & 0x3FU));
        return 4U;
    }
    return 0U;
}

static size_t unescape_json_str(const char *src, size_t src_len, char *dst, size_t dst_cap) {
    if (dst_cap == 0U) return 0U;
    size_t out = 0U;
    for (size_t i = 0U; i < src_len && out + 1U < dst_cap; ++i) {
        char ch = src[i];
        if (ch == '\\' && i + 1U < src_len) {
            char nx = src[++i];
            switch (nx) {
                case '"':  dst[out++] = '"'; break;
                case '\\': dst[out++] = '\\'; break;
                case '/':  dst[out++] = '/'; break;
                case 'b':  dst[out++] = '\b'; break;
                case 'f':  dst[out++] = '\f'; break;
                case 'n':  dst[out++] = '\n'; break;
                case 'r':  dst[out++] = '\r'; break;
                case 't':  dst[out++] = '\t'; break;
                case 'u':
                    if (i + 4U < src_len) {
                        uint32_t cp = parse_hex4(src + i + 1U);
                        i += 4U;
                        if (cp >= 0xD800U && cp <= 0xDBFFU && i + 6U < src_len &&
                            src[i + 1U] == '\\' && src[i + 2U] == 'u') {
                            uint32_t lo = parse_hex4(src + i + 3U);
                            if (lo >= 0xDC00U && lo <= 0xDFFFU) {
                                cp = 0x10000U + (((cp - 0xD800U) << 10) | (lo - 0xDC00U));
                                i += 6U;
                            }
                        }
                        out += encode_utf8(cp, dst + out, dst_cap - 1U - out);
                    }
                    break;
                default:
                    dst[out++] = nx;
                    break;
            }
        } else {
            dst[out++] = ch;
        }
    }
    dst[out] = '\0';
    return out;
}

static const char *pool_intern_tok(ds_theory_exam_pack_t *pack, const char *json, const jsmntok_t *tok) {
    if (tok == nullptr || tok->end < tok->start) return "";
    size_t raw_len = (size_t)(tok->end - tok->start);
    size_t avail = (pack->string_pool_used < pack->string_pool_cap)
        ? (pack->string_pool_cap - pack->string_pool_used) : 0U;
    if (avail < 2U) return "";
    char *dst = pack->string_pool + pack->string_pool_used;
    size_t written = unescape_json_str(json + tok->start, raw_len, dst, avail);
    pack->string_pool_used += written + 1U;
    return dst;
}

static void copy_tok_buf(char *dst, size_t cap, const char *json, const jsmntok_t *tok) {
    if (tok == nullptr || tok->end < tok->start) {
        if (cap > 0U) dst[0] = '\0';
        return;
    }
    unescape_json_str(json + tok->start, (size_t)(tok->end - tok->start), dst, cap);
}

static int parse_lang_map(
    ds_theory_exam_pack_t *pack,
    const char *json,
    const jsmntok_t *toks,
    int ntoks,
    int obj_idx,
    const char *out_texts[DS_LANG_COUNT]
) {
    for (int l = 0; l < DS_LANG_COUNT; ++l) out_texts[l] = "";
    if (obj_idx >= ntoks || toks[obj_idx].type != JSMN_OBJECT) {
        return skip_tok(toks, ntoks, obj_idx);
    }
    int cur = obj_idx + 1;
    for (int i = 0; i < toks[obj_idx].size && cur + 1 < ntoks; ++i) {
        const jsmntok_t *k = &toks[cur];
        const jsmntok_t *v = &toks[cur + 1];
        if (tok_eq(json, k, "en")) out_texts[DS_LANG_EN] = pool_intern_tok(pack, json, v);
        else if (tok_eq(json, k, "de")) out_texts[DS_LANG_DE] = pool_intern_tok(pack, json, v);
        else if (tok_eq(json, k, "ru")) out_texts[DS_LANG_RU] = pool_intern_tok(pack, json, v);
        else if (tok_eq(json, k, "es")) out_texts[DS_LANG_ES] = pool_intern_tok(pack, json, v);
        else if (tok_eq(json, k, "fr")) out_texts[DS_LANG_FR] = pool_intern_tok(pack, json, v);
        cur = skip_tok(toks, ntoks, cur + 1);
    }
    /* Fallback to English or German if any language key was omitted in a community pack */
    const char *fb = (out_texts[DS_LANG_EN][0] != '\0') ? out_texts[DS_LANG_EN] : out_texts[DS_LANG_DE];
    for (int l = 0; l < DS_LANG_COUNT; ++l) {
        if (out_texts[l][0] == '\0') out_texts[l] = fb;
    }
    return cur;
}

static ds_exam_media_kind_t parse_media_kind(const char *json, const jsmntok_t *tok) {
    if (tok_eq(json, tok, "sign") || tok_eq(json, tok, "sign_code")) return DS_EXAM_MEDIA_SIGN_CODE;
    if (tok_eq(json, tok, "image")) return DS_EXAM_MEDIA_IMAGE;
    if (tok_eq(json, tok, "scene3d") || tok_eq(json, tok, "scene_3d")) return DS_EXAM_MEDIA_SCENE_3D;
    return DS_EXAM_MEDIA_NONE;
}

static ds_license_cat_id_t cat_id_from_code(const char *code) {
    if (code == nullptr || code[0] == '\0') return DS_LIC_B;
    const ds_license_cat_t *c = ds_license_cat_find_by_code(code);
    if (c != nullptr) return c->id;
    if (strcmp(code, "A1") == 0 || strcmp(code, "A2") == 0) return DS_LIC_A;
    if (strcmp(code, "C1") == 0) return DS_LIC_C;
    if (strcmp(code, "C1E") == 0) return DS_LIC_CE;
    if (strcmp(code, "D1") == 0) return DS_LIC_D;
    if (strcmp(code, "D1E") == 0) return DS_LIC_DE;
    if (strcmp(code, "L") == 0 || strcmp(code, "T") == 0) return DS_LIC_LT;
    return DS_LIC_B;
}

void ds_theory_pack_free(ds_theory_exam_pack_t *pack) {
    if (pack == nullptr) return;
    free(pack->owned_questions);
    free(pack->string_pool);
    *pack = (ds_theory_exam_pack_t){};
}

ds_result_t ds_theory_pack_load_json(const char *json, size_t len, ds_theory_exam_pack_t *out) {
    if (json == nullptr || out == nullptr || len == 0U) return DS_ERR_INVALID_ARG;
    ds_theory_pack_free(out);

    jsmn_parser p;
    jsmn_init(&p);
    int needed = jsmn_parse(&p, json, len, nullptr, 0U);
    if (needed < 1) return DS_ERR_FORMAT;

    jsmntok_t *toks = calloc((size_t)needed, sizeof(jsmntok_t));
    if (toks == nullptr) return DS_ERR_OUT_OF_MEMORY;

    jsmn_init(&p);
    int ntoks = jsmn_parse(&p, json, len, toks, (unsigned int)needed);
    if (ntoks < 1 || toks[0].type != JSMN_OBJECT) {
        free(toks);
        return DS_ERR_FORMAT;
    }

    /* Defaults aligned with official German FeV / StVO Class B theoretical examination */
    memcpy(out->country_iso, "DE", 3);
    memcpy(out->category_code, "B", 2);
    memcpy(out->law_code, "StVO", 5);
    memcpy(out->pack_title, "Germany StVO Theory Pack", 25);
    out->license_category = DS_LIC_B;
    out->time_limit_minutes = 45U;
    out->max_penalty_points_to_pass = 10U;
    out->max_five_point_errors = 1U;
    out->questions_per_exam = 30U;

    /* Allocate generous string pool (unescaped strings are always <= original JSON length + null terms) */
    out->string_pool_cap = len + 4096U;
    out->string_pool = malloc(out->string_pool_cap);
    if (out->string_pool == nullptr) {
        free(toks);
        return DS_ERR_OUT_OF_MEMORY;
    }
    out->string_pool_used = 0U;

    int cur = 1;
    for (int i = 0; i < toks[0].size && cur + 1 < ntoks; ++i) {
        const jsmntok_t *k = &toks[cur];
        const jsmntok_t *v = &toks[cur + 1];
        if (tok_eq(json, k, "country_iso")) {
            copy_tok_buf(out->country_iso, sizeof(out->country_iso), json, v);
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "category") || tok_eq(json, k, "license_category")) {
            copy_tok_buf(out->category_code, sizeof(out->category_code), json, v);
            out->license_category = cat_id_from_code(out->category_code);
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "law_code")) {
            copy_tok_buf(out->law_code, sizeof(out->law_code), json, v);
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "title")) {
            copy_tok_buf(out->pack_title, sizeof(out->pack_title), json, v);
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "time_limit_minutes")) {
            long tl = tok_long(json, v);
            if (tl > 0 && tl <= 180) out->time_limit_minutes = (uint16_t)tl;
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "max_penalty_points_to_pass")) {
            long mp = tok_long(json, v);
            if (mp >= 0 && mp <= 100) out->max_penalty_points_to_pass = (uint16_t)mp;
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "max_five_point_errors")) {
            long mf = tok_long(json, v);
            if (mf >= 0 && mf <= 10) out->max_five_point_errors = (uint16_t)mf;
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "questions_per_exam")) {
            long qp = tok_long(json, v);
            if (qp > 0 && qp <= DS_THEORY_MAX_SESSION_Q) out->questions_per_exam = (uint16_t)qp;
            cur = skip_tok(toks, ntoks, cur + 1);
        } else if (tok_eq(json, k, "questions") && v->type == JSMN_ARRAY) {
            int qcount = v->size;
            if (qcount > 0) {
                out->owned_questions = calloc((size_t)qcount, sizeof(ds_exam_question_t));
                if (out->owned_questions == nullptr) {
                    free(toks);
                    ds_theory_pack_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            size_t valid_q = 0U;
            int qcur = cur + 2;
            for (int qi = 0; qi < qcount && qcur < ntoks; ++qi) {
                if (toks[qcur].type != JSMN_OBJECT) {
                    qcur = skip_tok(toks, ntoks, qcur);
                    continue;
                }
                ds_exam_question_t *q = &out->owned_questions[valid_q];
                q->question_id = (uint32_t)(qi + 1);
                q->topic_code = "GENERAL";
                q->law_ref = "StVO";
                q->penalty_points = 3U;
                q->media_kind = DS_EXAM_MEDIA_NONE;
                q->media_ref = "";
                q->practice_spot = "";
                for (int l = 0; l < DS_LANG_COUNT; ++l) {
                    q->prompt[l] = "";
                    q->explanation[l] = "";
                }

                int fcur = qcur + 1;
                for (int fi = 0; fi < toks[qcur].size && fcur + 1 < ntoks; ++fi) {
                    const jsmntok_t *fk = &toks[fcur];
                    const jsmntok_t *fv = &toks[fcur + 1];
                    if (tok_eq(json, fk, "id") || tok_eq(json, fk, "question_id")) {
                        long qid = tok_long(json, fv);
                        if (qid > 0) q->question_id = (uint32_t)qid;
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "topic") || tok_eq(json, fk, "topic_code")) {
                        q->topic_code = pool_intern_tok(out, json, fv);
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "law_ref")) {
                        q->law_ref = pool_intern_tok(out, json, fv);
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "penalty_points") || tok_eq(json, fk, "points")) {
                        long pp = tok_long(json, fv);
                        if (pp >= 1 && pp <= 10) q->penalty_points = (uint8_t)pp;
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "media_kind")) {
                        q->media_kind = parse_media_kind(json, fv);
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "media_ref")) {
                        q->media_ref = pool_intern_tok(out, json, fv);
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "practice_spot")) {
                        q->practice_spot = pool_intern_tok(out, json, fv);
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    } else if (tok_eq(json, fk, "prompt")) {
                        fcur = parse_lang_map(out, json, toks, ntoks, fcur + 1, q->prompt);
                    } else if (tok_eq(json, fk, "explanation")) {
                        fcur = parse_lang_map(out, json, toks, ntoks, fcur + 1, q->explanation);
                    } else if (tok_eq(json, fk, "choices") && fv->type == JSMN_ARRAY) {
                        int ccur = fcur + 2;
                        for (int ci = 0; ci < fv->size && ccur < ntoks; ++ci) {
                            if (toks[ccur].type != JSMN_OBJECT || q->choice_count >= DS_EXAM_MAX_CHOICES) {
                                ccur = skip_tok(toks, ntoks, ccur);
                                continue;
                            }
                            ds_exam_choice_t *ch = &q->choices[q->choice_count];
                            ch->is_correct = false;
                            for (int l = 0; l < DS_LANG_COUNT; ++l) ch->text[l] = "";
                            int cf = ccur + 1;
                            for (int cfi = 0; cfi < toks[ccur].size && cf + 1 < ntoks; ++cfi) {
                                const jsmntok_t *ck = &toks[cf];
                                const jsmntok_t *cv = &toks[cf + 1];
                                if (tok_eq(json, ck, "correct") || tok_eq(json, ck, "is_correct")) {
                                    ch->is_correct = tok_bool(json, cv);
                                    cf = skip_tok(toks, ntoks, cf + 1);
                                } else if (tok_eq(json, ck, "text")) {
                                    cf = parse_lang_map(out, json, toks, ntoks, cf + 1, ch->text);
                                } else {
                                    cf = skip_tok(toks, ntoks, cf + 1);
                                }
                            }
                            q->choice_count++;
                            ccur = cf;
                        }
                        fcur = ccur;
                    } else {
                        fcur = skip_tok(toks, ntoks, fcur + 1);
                    }
                }
                if (q->choice_count >= 2U && q->prompt[DS_LANG_EN][0] != '\0') {
                    valid_q++;
                }
                qcur = fcur;
            }
            out->total_questions = valid_q;
            out->questions = out->owned_questions;
            cur = qcur;
        } else {
            cur = skip_tok(toks, ntoks, cur + 1);
        }
    }

    free(toks);
    if (out->total_questions == 0U) {
        ds_theory_pack_free(out);
        return DS_ERR_FORMAT;
    }
    return DS_OK;
}

/* ---------------- Grading & Mastery Engine ---------------- */

bool ds_theory_question_is_correct(const ds_exam_question_t *q, uint8_t selected_mask) {
    if (q == nullptr || q->choice_count == 0U) return false;
    uint8_t expected = 0U;
    for (uint8_t i = 0U; i < q->choice_count && i < DS_EXAM_MAX_CHOICES; ++i) {
        if (q->choices[i].is_correct) {
            expected |= (uint8_t)(1U << i);
        }
    }
    return expected != 0U && selected_mask == expected;
}

static ds_theory_mastery_t *find_or_add_mastery(ds_theory_session_t *s, uint32_t qid) {
    for (uint16_t i = 0U; i < s->mastery_count; ++i) {
        if (s->mastery[i].question_id == qid) return &s->mastery[i];
    }
    if (s->mastery_count < DS_THEORY_MAX_MASTERY) {
        ds_theory_mastery_t *m = &s->mastery[s->mastery_count++];
        *m = (ds_theory_mastery_t){.question_id = qid};
        return m;
    }
    return nullptr;
}

static const ds_theory_mastery_t *find_mastery_const(const ds_theory_session_t *s, uint32_t qid) {
    for (uint16_t i = 0U; i < s->mastery_count; ++i) {
        if (s->mastery[i].question_id == qid) return &s->mastery[i];
    }
    return nullptr;
}

static void record_mastery_outcome(ds_theory_session_t *s, uint32_t qid, bool ok) {
    ds_theory_mastery_t *m = find_or_add_mastery(s, qid);
    if (m == nullptr) return;
    if (ok) {
        if (m->streak < 10U) m->streak++;
        if (m->correct_count < 60000U) m->correct_count++;
    } else {
        m->streak = 0U;
        if (m->wrong_count < 60000U) m->wrong_count++;
    }
}

void ds_theory_session_init(ds_theory_session_t *s) {
    if (s == nullptr) return;
    *s = (ds_theory_session_t){};
}

static uint32_t lcg_next(uint32_t *st) {
    *st = (*st * 1664525U) + 1013904223U;
    return *st;
}

static int study_priority_score(const ds_theory_session_t *s, uint32_t qid) {
    const ds_theory_mastery_t *m = find_mastery_const(s, qid);
    if (m == nullptr) return 200;             /* Unseen question: high priority */
    if (m->streak == 0U && m->wrong_count > 0U) {
        return 300 + (int)(m->wrong_count > 50U ? 50U : m->wrong_count); /* Missed recently: highest priority! */
    }
    if (m->streak == 1U) return 100;          /* Seen once right, needs 2nd confirmation */
    return 10 - (int)(m->streak > 10U ? 10U : m->streak); /* Mastered */
}

ds_result_t ds_theory_session_start(
    ds_theory_session_t *s,
    const ds_theory_exam_pack_t *pack,
    ds_theory_mode_t mode,
    const char *topic_filter,
    uint32_t seed
) {
    if (s == nullptr || pack == nullptr || pack->questions == nullptr || pack->total_questions == 0U) {
        return DS_ERR_INVALID_ARG;
    }

    /* Preserve cross-session mastery array while resetting active session fields */
    s->pack = pack;
    s->mode = mode;
    s->state = DS_THEORY_IN_PROGRESS;
    s->topic_filter[0] = '\0';
    if (topic_filter != nullptr && topic_filter[0] != '\0' && strcmp(topic_filter, "ALL") != 0) {
        size_t fl = strlen(topic_filter);
        if (fl >= sizeof(s->topic_filter)) fl = sizeof(s->topic_filter) - 1U;
        memcpy(s->topic_filter, topic_filter, fl);
        s->topic_filter[fl] = '\0';
    }

    s->question_count = 0U;
    s->current_index = 0U;
    s->elapsed_s = 0.0f;
    s->time_limit_s = (mode == DS_THEORY_MODE_EXAM) ? ((float)pack->time_limit_minutes * 60.0f) : 0.0f;
    s->total_penalty_points = 0U;
    s->five_point_errors = 0U;
    s->correct_count = 0U;
    s->wrong_count = 0U;
    s->unanswered_count = 0U;
    s->failed_by_five_point_rule = false;
    memset(s->selected_mask, 0, sizeof(s->selected_mask));
    memset(s->checked, 0, sizeof(s->checked));
    memset(s->flagged, 0, sizeof(s->flagged));
    memset(s->is_correct, 0, sizeof(s->is_correct));

    bool mistakes_only = (strcmp(s->topic_filter, "MISTAKES") == 0);
    for (size_t i = 0U; i < pack->total_questions && s->question_count < DS_THEORY_MAX_SESSION_Q; ++i) {
        const ds_exam_question_t *q = &pack->questions[i];
        if (mistakes_only) {
            const ds_theory_mastery_t *m = find_mastery_const(s, q->question_id);
            if (m == nullptr || m->wrong_count == 0U || m->streak >= 2U) continue;
        } else if (s->topic_filter[0] != '\0') {
            if (strcmp(q->topic_code, s->topic_filter) != 0) continue;
        }
        s->order[s->question_count++] = (uint16_t)i;
    }

    /* If MISTAKES filter is empty (user has no open mistakes!), gracefully fall back to full pack */
    if (s->question_count == 0U) {
        s->topic_filter[0] = '\0';
        for (size_t i = 0U; i < pack->total_questions && s->question_count < DS_THEORY_MAX_SESSION_Q; ++i) {
            s->order[s->question_count++] = (uint16_t)i;
        }
    }

    uint32_t rng = seed != 0U ? seed : 0x70672026U;
    if (mode == DS_THEORY_MODE_EXAM) {
        /* Fisher-Yates shuffle then trim to official questions_per_exam (e.g. 30 for Germany Class B) */
        for (uint16_t i = s->question_count; i > 1U; --i) {
            uint16_t j = (uint16_t)(lcg_next(&rng) % i);
            uint16_t tmp = s->order[i - 1U];
            s->order[i - 1U] = s->order[j];
            s->order[j] = tmp;
        }
        if (pack->questions_per_exam > 0U && s->question_count > pack->questions_per_exam) {
            s->question_count = pack->questions_per_exam;
        }
    } else if (mode == DS_THEORY_MODE_STUDY) {
        /* Shuffle slightly first for variety, then stable-sort by spaced-mastery priority descending */
        for (uint16_t i = s->question_count; i > 1U; --i) {
            uint16_t j = (uint16_t)(lcg_next(&rng) % i);
            uint16_t tmp = s->order[i - 1U];
            s->order[i - 1U] = s->order[j];
            s->order[j] = tmp;
        }
        for (uint16_t i = 1U; i < s->question_count; ++i) {
            uint16_t key = s->order[i];
            int kscore = study_priority_score(s, pack->questions[key].question_id);
            uint16_t j = i;
            while (j > 0U && study_priority_score(s, pack->questions[s->order[j - 1U]].question_id) < kscore) {
                s->order[j] = s->order[j - 1U];
                --j;
            }
            s->order[j] = key;
        }
    }

    s->unanswered_count = s->question_count;
    return DS_OK;
}

void ds_theory_session_tick(ds_theory_session_t *s, float dt) {
    if (s == nullptr || s->state != DS_THEORY_IN_PROGRESS || dt <= 0.0f) return;
    s->elapsed_s += dt;
    if (s->mode == DS_THEORY_MODE_EXAM && s->time_limit_s > 0.0f && s->elapsed_s >= s->time_limit_s) {
        s->elapsed_s = s->time_limit_s;
        ds_theory_session_submit(s);
    }
}

bool ds_theory_session_toggle_choice(ds_theory_session_t *s, uint8_t choice_idx) {
    if (s == nullptr || s->pack == nullptr || s->state != DS_THEORY_IN_PROGRESS) return false;
    if (s->current_index >= s->question_count) return false;
    /* In Lesson/Study mode, lock choices once already checked */
    if (s->mode != DS_THEORY_MODE_EXAM && s->checked[s->current_index] != 0U) return false;
    const ds_exam_question_t *q = &s->pack->questions[s->order[s->current_index]];
    if (choice_idx >= q->choice_count || choice_idx >= DS_EXAM_MAX_CHOICES) return false;
    s->selected_mask[s->current_index] ^= (uint8_t)(1U << choice_idx);
    return true;
}

void ds_theory_session_toggle_flag(ds_theory_session_t *s) {
    if (s == nullptr || s->state != DS_THEORY_IN_PROGRESS) return;
    if (s->current_index >= s->question_count) return;
    s->flagged[s->current_index] = s->flagged[s->current_index] ? 0U : 1U;
}

bool ds_theory_session_goto(ds_theory_session_t *s, uint16_t index) {
    if (s == nullptr || index >= s->question_count) return false;
    s->current_index = index;
    return true;
}

bool ds_theory_session_check_current(ds_theory_session_t *s) {
    if (s == nullptr || s->pack == nullptr || s->state != DS_THEORY_IN_PROGRESS) return false;
    if (s->current_index >= s->question_count) return false;
    uint16_t i = s->current_index;
    const ds_exam_question_t *q = &s->pack->questions[s->order[i]];
    bool ok = ds_theory_question_is_correct(q, s->selected_mask[i]);
    if (s->checked[i] == 0U) {
        s->checked[i] = 1U;
        s->is_correct[i] = ok ? 1U : 0U;
        record_mastery_outcome(s, q->question_id, ok);
        if (ok) {
            s->correct_count++;
        } else {
            s->wrong_count++;
            s->total_penalty_points += q->penalty_points;
            if (q->penalty_points >= 5U) s->five_point_errors++;
        }
        if (s->unanswered_count > 0U) s->unanswered_count--;
    }
    return ok;
}

void ds_theory_session_submit(ds_theory_session_t *s) {
    if (s == nullptr || s->pack == nullptr || s->state != DS_THEORY_IN_PROGRESS) return;

    s->total_penalty_points = 0U;
    s->five_point_errors = 0U;
    s->correct_count = 0U;
    s->wrong_count = 0U;
    s->unanswered_count = 0U;
    s->failed_by_five_point_rule = false;

    for (uint16_t i = 0U; i < s->question_count; ++i) {
        const ds_exam_question_t *q = &s->pack->questions[s->order[i]];
        bool ok = ds_theory_question_is_correct(q, s->selected_mask[i]);
        if (s->selected_mask[i] == 0U) s->unanswered_count++;
        if (s->checked[i] == 0U) {
            record_mastery_outcome(s, q->question_id, ok);
        }
        s->checked[i] = 1U;
        s->is_correct[i] = ok ? 1U : 0U;
        if (ok) {
            s->correct_count++;
        } else {
            s->wrong_count++;
            s->total_penalty_points += q->penalty_points;
            if (q->penalty_points >= 5U) s->five_point_errors++;
        }
    }

    if (s->mode == DS_THEORY_MODE_EXAM) {
        bool too_many_pts = (s->total_penalty_points > s->pack->max_penalty_points_to_pass);
        bool too_many_5pt = (s->five_point_errors > s->pack->max_five_point_errors);
        s->failed_by_five_point_rule = (!too_many_pts && too_many_5pt);
        s->state = (too_many_pts || too_many_5pt) ? DS_THEORY_FAILED : DS_THEORY_PASSED;
    } else {
        s->state = DS_THEORY_FINISHED_STUDY;
    }
}

uint16_t ds_theory_session_mastered_count(const ds_theory_session_t *s, const ds_theory_exam_pack_t *pack) {
    if (s == nullptr || pack == nullptr) return 0U;
    uint16_t count = 0U;
    for (size_t i = 0U; i < pack->total_questions; ++i) {
        const ds_theory_mastery_t *m = find_mastery_const(s, pack->questions[i].question_id);
        if (m != nullptr && m->streak >= 2U) count++;
    }
    return count;
}

/* ---------------- Mastery JSON persistence ---------------- */

void ds_theory_session_load_mastery_json(ds_theory_session_t *s, const char *json, size_t len) {
    if (s == nullptr || json == nullptr || len == 0U) return;
    jsmn_parser p;
    jsmn_init(&p);
    int needed = jsmn_parse(&p, json, len, nullptr, 0U);
    if (needed < 1) return;
    jsmntok_t *toks = calloc((size_t)needed, sizeof(jsmntok_t));
    if (toks == nullptr) return;
    jsmn_init(&p);
    int ntoks = jsmn_parse(&p, json, len, toks, (unsigned int)needed);
    if (ntoks < 1 || toks[0].type != JSMN_ARRAY) {
        free(toks);
        return;
    }

    s->mastery_count = 0U;
    int cur = 1;
    for (int i = 0; i < toks[0].size && cur < ntoks && s->mastery_count < DS_THEORY_MAX_MASTERY; ++i) {
        if (toks[cur].type != JSMN_OBJECT) {
            cur = skip_tok(toks, ntoks, cur);
            continue;
        }
        ds_theory_mastery_t m = {};
        int f = cur + 1;
        for (int j = 0; j < toks[cur].size && f + 1 < ntoks; ++j) {
            const jsmntok_t *k = &toks[f];
            const jsmntok_t *v = &toks[f + 1];
            if (tok_eq(json, k, "id")) m.question_id = (uint32_t)tok_long(json, v);
            else if (tok_eq(json, k, "s")) m.streak = (uint8_t)tok_long(json, v);
            else if (tok_eq(json, k, "c")) m.correct_count = (uint16_t)tok_long(json, v);
            else if (tok_eq(json, k, "w")) m.wrong_count = (uint16_t)tok_long(json, v);
            f = skip_tok(toks, ntoks, f + 1);
        }
        if (m.question_id > 0U) {
            s->mastery[s->mastery_count++] = m;
        }
        cur = f;
    }
    free(toks);
}

size_t ds_theory_session_write_mastery_json(const ds_theory_session_t *s, char *out, size_t cap) {
    if (out == nullptr || cap < 4U) return 0U;
    if (s == nullptr) {
        memcpy(out, "[]", 3);
        return 2U;
    }
    size_t pos = 0U;
    out[pos++] = '[';
    for (uint16_t i = 0U; i < s->mastery_count; ++i) {
        int n = snprintf(
            out + pos, cap - pos,
            "%s{\"id\":%u,\"s\":%u,\"c\":%u,\"w\":%u}",
            (i > 0U ? "," : ""),
            (unsigned)s->mastery[i].question_id,
            (unsigned)s->mastery[i].streak,
            (unsigned)s->mastery[i].correct_count,
            (unsigned)s->mastery[i].wrong_count
        );
        if (n < 0 || pos + (size_t)n + 2U >= cap) break;
        pos += (size_t)n;
    }
    out[pos++] = ']';
    out[pos] = '\0';
    return pos;
}

/* ---------------- JSON state serializer for thin JS UI ---------------- */

static void append_raw(char *out, size_t cap, size_t *pos, const char *s) {
    if (s == nullptr) return;
    while (*s != '\0' && *pos + 1U < cap) {
        out[(*pos)++] = *s++;
    }
    out[*pos] = '\0';
}

static void append_json_str(char *out, size_t cap, size_t *pos, const char *s) {
    if (*pos + 2U >= cap) return;
    out[(*pos)++] = '"';
    if (s != nullptr) {
        for (; *s != '\0' && *pos + 6U < cap; ++s) {
            unsigned char ch = (unsigned char)*s;
            if (ch == '"') { out[(*pos)++] = '\\'; out[(*pos)++] = '"'; }
            else if (ch == '\\') { out[(*pos)++] = '\\'; out[(*pos)++] = '\\'; }
            else if (ch == '\n') { out[(*pos)++] = '\\'; out[(*pos)++] = 'n'; }
            else if (ch == '\r') { out[(*pos)++] = '\\'; out[(*pos)++] = 'r'; }
            else if (ch == '\t') { out[(*pos)++] = '\\'; out[(*pos)++] = 't'; }
            else if (ch < 0x20U) { /* skip control char */ }
            else { out[(*pos)++] = (char)ch; }
        }
    }
    if (*pos + 1U < cap) out[(*pos)++] = '"';
    out[*pos] = '\0';
}

static const char *pick_lang_str(const char *const arr[DS_LANG_COUNT], ds_lang_t lang) {
    uint8_t idx = ((uint8_t)lang < DS_LANG_COUNT) ? (uint8_t)lang : (uint8_t)DS_LANG_EN;
    if (arr[idx] != nullptr && arr[idx][0] != '\0') return arr[idx];
    if (arr[DS_LANG_EN] != nullptr && arr[DS_LANG_EN][0] != '\0') return arr[DS_LANG_EN];
    if (arr[DS_LANG_DE] != nullptr && arr[DS_LANG_DE][0] != '\0') return arr[DS_LANG_DE];
    return "";
}

size_t ds_theory_session_write_state_json(
    const ds_theory_session_t *s,
    ds_lang_t lang,
    char *out,
    size_t cap
) {
    if (out == nullptr || cap < 32U) return 0U;
    if (s == nullptr || s->pack == nullptr) {
        int n = snprintf(out, cap, "{\"loaded\":false}");
        return n > 0 ? (size_t)n : 0U;
    }

    const ds_theory_exam_pack_t *pk = s->pack;
    uint16_t mastered = ds_theory_session_mastered_count(s, pk);
    uint16_t open_mistakes = 0U;
    for (size_t i = 0U; i < pk->total_questions; ++i) {
        const ds_theory_mastery_t *m = find_mastery_const(s, pk->questions[i].question_id);
        if (m != nullptr && m->wrong_count > 0U && m->streak < 2U) open_mistakes++;
    }

    float rem_s = (s->time_limit_s > 0.0f) ? (s->time_limit_s - s->elapsed_s) : 0.0f;
    if (rem_s < 0.0f) rem_s = 0.0f;

    size_t pos = 0U;
    out[0] = '\0';
    append_raw(out, cap, &pos, "{\"loaded\":true,\"country\":");
    append_json_str(out, cap, &pos, pk->country_iso);
    append_raw(out, cap, &pos, ",\"category\":");
    append_json_str(out, cap, &pos, pk->category_code);
    append_raw(out, cap, &pos, ",\"law_code\":");
    append_json_str(out, cap, &pos, pk->law_code);
    append_raw(out, cap, &pos, ",\"pack_title\":");
    append_json_str(out, cap, &pos, pk->pack_title);
    append_raw(out, cap, &pos, ",\"topic_filter\":");
    append_json_str(out, cap, &pos, s->topic_filter[0] ? s->topic_filter : "ALL");

    int n = snprintf(
        out + pos, cap - pos,
        ",\"mode\":%u,\"state\":%u,\"total_pack_q\":%u,\"mastered_q\":%u,\"open_mistakes\":%u"
        ",\"q_count\":%u,\"cur\":%u,\"elapsed_s\":%.1f,\"rem_s\":%.1f,\"time_limit_min\":%u"
        ",\"max_fp\":%u,\"max_5fp\":%u,\"exam_q\":%u"
        ",\"fp\":%u,\"five_pt_err\":%u,\"failed_5pt\":%s"
        ",\"correct\":%u,\"wrong\":%u,\"unanswered\":%u",
        (unsigned)s->mode, (unsigned)s->state,
        (unsigned)pk->total_questions, (unsigned)mastered, (unsigned)open_mistakes,
        (unsigned)s->question_count, (unsigned)s->current_index,
        s->elapsed_s, rem_s, (unsigned)pk->time_limit_minutes,
        (unsigned)pk->max_penalty_points_to_pass, (unsigned)pk->max_five_point_errors,
        (unsigned)pk->questions_per_exam,
        (unsigned)s->total_penalty_points, (unsigned)s->five_point_errors,
        s->failed_by_five_point_rule ? "true" : "false",
        (unsigned)s->correct_count, (unsigned)s->wrong_count, (unsigned)s->unanswered_count
    );
    if (n > 0 && pos + (size_t)n < cap) pos += (size_t)n;

    /* Distinct topics summary (with per-topic total & mastered counts) */
    const char *topics[16] = {};
    uint16_t topic_tot[16] = {};
    uint16_t topic_mas[16] = {};
    uint16_t topic_n = 0U;
    for (size_t i = 0U; i < pk->total_questions; ++i) {
        const char *tc = pk->questions[i].topic_code;
        uint16_t ti = 0U;
        for (; ti < topic_n; ++ti) {
            if (strcmp(topics[ti], tc) == 0) break;
        }
        if (ti == topic_n && topic_n < 16U) {
            topics[topic_n] = tc;
            topic_n++;
        }
        if (ti < topic_n) {
            topic_tot[ti]++;
            const ds_theory_mastery_t *m = find_mastery_const(s, pk->questions[i].question_id);
            if (m != nullptr && m->streak >= 2U) topic_mas[ti]++;
        }
    }
    append_raw(out, cap, &pos, ",\"topics\":[");
    for (uint16_t ti = 0U; ti < topic_n; ++ti) {
        if (ti > 0U) append_raw(out, cap, &pos, ",");
        append_raw(out, cap, &pos, "{\"code\":");
        append_json_str(out, cap, &pos, topics[ti]);
        n = snprintf(out + pos, cap - pos, ",\"total\":%u,\"mastered\":%u}",
                     (unsigned)topic_tot[ti], (unsigned)topic_mas[ti]);
        if (n > 0 && pos + (size_t)n < cap) pos += (size_t)n;
    }
    append_raw(out, cap, &pos, "],\"items\":[");

    /* Compact per-question strip items for navigator & exam review */
    for (uint16_t i = 0U; i < s->question_count; ++i) {
        const ds_exam_question_t *qi = &pk->questions[s->order[i]];
        n = snprintf(
            out + pos, cap - pos,
            "%s{\"i\":%u,\"id\":%u,\"fp\":%u,\"ans\":%u,\"flg\":%u,\"chk\":%u,\"ok\":%u}",
            (i > 0U ? "," : ""),
            (unsigned)i, (unsigned)qi->question_id, (unsigned)qi->penalty_points,
            (unsigned)(s->selected_mask[i] != 0U ? 1U : 0U),
            (unsigned)s->flagged[i], (unsigned)s->checked[i], (unsigned)s->is_correct[i]
        );
        if (n < 0 || pos + (size_t)n + 32U >= cap) break;
        pos += (size_t)n;
    }
    append_raw(out, cap, &pos, "]");

    /* Active question detail payload */
    if (s->current_index < s->question_count) {
        uint16_t ci = s->current_index;
        const ds_exam_question_t *q = &pk->questions[s->order[ci]];
        bool reveal = (s->checked[ci] != 0U || s->state == DS_THEORY_PASSED ||
                       s->state == DS_THEORY_FAILED || s->state == DS_THEORY_FINISHED_STUDY);
        uint8_t correct_choices = 0U;
        for (uint8_t c = 0U; c < q->choice_count; ++c) {
            if (q->choices[c].is_correct) correct_choices++;
        }

        append_raw(out, cap, &pos, ",\"q\":{");
        n = snprintf(
            out + pos, cap - pos,
            "\"id\":%u,\"fp\":%u,\"media_kind\":%u,\"sel_mask\":%u,\"flagged\":%s,\"checked\":%s,\"ok\":%s,\"multi\":%s",
            (unsigned)q->question_id, (unsigned)q->penalty_points, (unsigned)q->media_kind,
            (unsigned)s->selected_mask[ci],
            s->flagged[ci] ? "true" : "false",
            s->checked[ci] ? "true" : "false",
            s->is_correct[ci] ? "true" : "false",
            correct_choices > 1U ? "true" : "false"
        );
        if (n > 0 && pos + (size_t)n < cap) pos += (size_t)n;

        append_raw(out, cap, &pos, ",\"topic\":");
        append_json_str(out, cap, &pos, q->topic_code);
        append_raw(out, cap, &pos, ",\"law_ref\":");
        append_json_str(out, cap, &pos, q->law_ref);
        append_raw(out, cap, &pos, ",\"media_ref\":");
        append_json_str(out, cap, &pos, q->media_ref);
        append_raw(out, cap, &pos, ",\"practice_spot\":");
        append_json_str(out, cap, &pos, q->practice_spot);
        append_raw(out, cap, &pos, ",\"prompt\":");
        append_json_str(out, cap, &pos, pick_lang_str(q->prompt, lang));
        if (reveal) {
            append_raw(out, cap, &pos, ",\"explanation\":");
            append_json_str(out, cap, &pos, pick_lang_str(q->explanation, lang));
        } else {
            append_raw(out, cap, &pos, ",\"explanation\":\"\"");
        }
        append_raw(out, cap, &pos, ",\"choices\":[");
        for (uint8_t c = 0U; c < q->choice_count; ++c) {
            if (c > 0U) append_raw(out, cap, &pos, ",");
            append_raw(out, cap, &pos, "{\"text\":");
            append_json_str(out, cap, &pos, pick_lang_str(q->choices[c].text, lang));
            bool sel = ((s->selected_mask[ci] & (1U << c)) != 0U);
            n = snprintf(
                out + pos, cap - pos,
                ",\"sel\":%s,\"correct\":%s}",
                sel ? "true" : "false",
                reveal ? (q->choices[c].is_correct ? "true" : "false") : "null"
            );
            if (n > 0 && pos + (size_t)n < cap) pos += (size_t)n;
        }
        append_raw(out, cap, &pos, "]}");
    }

    append_raw(out, cap, &pos, "}");
    return pos;
}
