/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.7.0 TheoryExamPack, Smart Study & TÜV Mock Exam tests */

#include "core/types.h"
#include "exam/exam_pack.h"
#include "test_harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_pack_file(const char *rel_path, size_t *out_len) {
    const char *prefixes[] = { "", "../", "../../" };
    char full_path[512];
    FILE *fp = nullptr;
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
        snprintf(full_path, sizeof(full_path), "%s%s", prefixes[i], rel_path);
        fp = fopen(full_path, "rb");
        if (fp != nullptr) break;
    }
    if (fp == nullptr) return nullptr;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return nullptr;
    }
    long sz = ftell(fp);
    if (sz <= 0 || sz > 2 * 1024 * 1024) {
        fclose(fp);
        return nullptr;
    }
    rewind(fp);
    char *buf = malloc((size_t)sz + 1U);
    if (buf == nullptr) {
        fclose(fp);
        return nullptr;
    }
    size_t nread = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[nread] = '\0';
    *out_len = nread;
    return buf;
}

static uint8_t correct_mask_for(const ds_exam_question_t *q) {
    uint8_t m = 0;
    for (uint8_t c = 0; c < q->choice_count; ++c) {
        if (q->choices[c].is_correct) m |= (uint8_t)(1U << c);
    }
    return m;
}

static uint8_t wrong_mask_for(const ds_exam_question_t *q) {
    uint8_t corr = correct_mask_for(q);
    /* Pick a non-empty mask guaranteed not to match corr. */
    for (uint8_t c = 0; c < q->choice_count; ++c) {
        if (!q->choices[c].is_correct) return (uint8_t)(1U << c);
    }
    return (uint8_t)(corr ^ 1U);
}

static void select_mask_on_current(ds_theory_session_t *s, uint8_t target_mask) {
    uint16_t idx = s->current_index;
    uint8_t cur = s->selected_mask[idx];
    for (uint8_t c = 0; c < DS_EXAM_MAX_CHOICES; ++c) {
        if (((cur ^ target_mask) & (1U << c)) != 0U) {
            ds_theory_session_toggle_choice(s, c);
        }
    }
}

void test_v070_run(void) {
    /* 1. Version >= 0.7.0 check */
    DS_CHECK(DS_VERSION_MAJOR > 0 || DS_VERSION_MINOR >= 7);

    /* 2. Load all 6 real external German StVO/FeV JSON theory packs from disk */
    const struct {
        const char *path;
        const char *cat;
        size_t expected_total;
        uint16_t expected_exam_q;
        uint16_t expected_minutes;
    } packs[] = {
        { "assets/exams/DE/B/pack.json",  "B",  36, 30, 45 },
        { "assets/exams/DE/AM/pack.json", "AM", 24, 20, 35 },
        { "assets/exams/DE/BE/pack.json", "BE", 24, 20, 35 },
        { "assets/exams/DE/C/pack.json",  "C",  24, 20, 35 },
        { "assets/exams/DE/D/pack.json",  "D",  24, 20, 35 },
        { "assets/exams/DE/L/pack.json",  "L",  24, 20, 35 },
    };

    for (size_t i = 0; i < sizeof(packs) / sizeof(packs[0]); ++i) {
        size_t len = 0;
        char *raw = read_pack_file(packs[i].path, &len);
        DS_CHECK(raw != nullptr && len > 1000);
        if (raw == nullptr) continue;

        ds_theory_exam_pack_t pack = {};
        DS_CHECK(ds_theory_pack_load_json(raw, len, &pack) == DS_OK);
        free(raw);

        DS_CHECK(strcmp(pack.country_iso, "DE") == 0);
        DS_CHECK(strcmp(pack.category_code, packs[i].cat) == 0);
        DS_CHECK(pack.time_limit_minutes == packs[i].expected_minutes);
        DS_CHECK(pack.max_penalty_points_to_pass == 10);
        DS_CHECK(pack.max_five_point_errors == 1);
        DS_CHECK(pack.total_questions == packs[i].expected_total);
        DS_CHECK(pack.questions_per_exam == packs[i].expected_exam_q);

        for (size_t q = 0; q < pack.total_questions; ++q) {
            const ds_exam_question_t *qq = &pack.questions[q];
            DS_CHECK(qq->question_id > 0);
            DS_CHECK(qq->penalty_points >= 2 && qq->penalty_points <= 5);
            DS_CHECK(qq->choice_count >= 2 && qq->choice_count <= DS_EXAM_MAX_CHOICES);
            DS_CHECK(qq->topic_code != nullptr && qq->topic_code[0] != '\0');
            DS_CHECK(qq->law_ref != nullptr && qq->law_ref[0] != '\0');
            DS_CHECK(correct_mask_for(qq) != 0);
            for (uint8_t lang = 0; lang < DS_LANG_COUNT; ++lang) {
                DS_CHECK(qq->prompt[lang] != nullptr && qq->prompt[lang][0] != '\0');
                DS_CHECK(qq->explanation[lang] != nullptr && qq->explanation[lang][0] != '\0');
                for (uint8_t c = 0; c < qq->choice_count; ++c) {
                    DS_CHECK(qq->choices[c].text[lang] != nullptr && qq->choices[c].text[lang][0] != '\0');
                }
            }
        }
        ds_theory_pack_free(&pack);
    }

    /* 3. Load Category B pack for detailed grading, FeV 2x5 rule, Smart Study & JSON serialization tests */
    size_t blen = 0;
    char *braw = read_pack_file("assets/exams/DE/B/pack.json", &blen);
    DS_CHECK(braw != nullptr && blen > 1000);
    if (braw == nullptr) return;

    ds_theory_exam_pack_t pack_b = {};
    DS_CHECK(ds_theory_pack_load_json(braw, blen, &pack_b) == DS_OK);
    free(braw);

    /* Multi-choice exact grading check */
    const ds_exam_question_t *multi_q = nullptr;
    for (size_t i = 0; i < pack_b.total_questions; ++i) {
        uint8_t cm = correct_mask_for(&pack_b.questions[i]);
        /* Find a question with >= 2 correct choices */
        if (cm != 0 && (cm & (cm - 1U)) != 0) {
            multi_q = &pack_b.questions[i];
            break;
        }
    }
    DS_CHECK(multi_q != nullptr);
    if (multi_q != nullptr) {
        uint8_t full = correct_mask_for(multi_q);
        uint8_t partial = (uint8_t)(full & (uint8_t)(full - 1U)); /* drop lowest set bit */
        DS_CHECK(ds_theory_question_is_correct(multi_q, full));
        DS_CHECK(!ds_theory_question_is_correct(multi_q, partial));
        DS_CHECK(!ds_theory_question_is_correct(multi_q, 0));
        DS_CHECK(!ds_theory_question_is_correct(multi_q, (uint8_t)((1U << multi_q->choice_count) - 1U)));
    }

    /* 4. Official German FeV/TÜV Mock Exam grading tests */
    ds_theory_session_t sess = {};
    ds_theory_session_init(&sess);

    /* 4a. Perfect exam (0 FP) -> PASSED */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_EXAM, nullptr, 12345U) == DS_OK);
    DS_CHECK(sess.question_count == 30);
    DS_CHECK(sess.state == DS_THEORY_IN_PROGRESS);
    DS_CHECK_NEAR(sess.time_limit_s, 45.0f * 60.0f, 1e-3f);
    for (uint16_t i = 0; i < sess.question_count; ++i) {
        DS_CHECK(ds_theory_session_goto(&sess, i));
        const ds_exam_question_t *q = &pack_b.questions[sess.order[i]];
        select_mask_on_current(&sess, correct_mask_for(q));
    }
    ds_theory_session_submit(&sess);
    DS_CHECK(sess.state == DS_THEORY_PASSED);
    DS_CHECK(sess.total_penalty_points == 0);
    DS_CHECK(sess.five_point_errors == 0);
    DS_CHECK(sess.correct_count == 30);
    DS_CHECK(!sess.failed_by_five_point_rule);

    /* 4b. Official FeV 2 x 5-point error rule (5 + 5 = 10 FP -> AUTOMATIC FAIL!) */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_EXAM, nullptr, 777U) == DS_OK);
    int five_pt_missed = 0;
    for (uint16_t i = 0; i < sess.question_count; ++i) {
        DS_CHECK(ds_theory_session_goto(&sess, i));
        const ds_exam_question_t *q = &pack_b.questions[sess.order[i]];
        if (q->penalty_points == 5 && five_pt_missed < 2) {
            select_mask_on_current(&sess, wrong_mask_for(q));
            five_pt_missed++;
        } else {
            select_mask_on_current(&sess, correct_mask_for(q));
        }
    }
    DS_CHECK(five_pt_missed == 2);
    ds_theory_session_submit(&sess);
    DS_CHECK(sess.total_penalty_points == 10);
    DS_CHECK(sess.five_point_errors == 2);
    DS_CHECK(sess.failed_by_five_point_rule);
    DS_CHECK(sess.state == DS_THEORY_FAILED);

    /* 4c. 10 FP with only ONE 5-point error (5 + 3 + 2 = 10 FP -> PASSED!) */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_EXAM, nullptr, 777U) == DS_OK);
    bool missed5 = false, missed3 = false, missed2 = false;
    for (uint16_t i = 0; i < sess.question_count; ++i) {
        DS_CHECK(ds_theory_session_goto(&sess, i));
        const ds_exam_question_t *q = &pack_b.questions[sess.order[i]];
        if (q->penalty_points == 5 && !missed5) {
            select_mask_on_current(&sess, wrong_mask_for(q));
            missed5 = true;
        } else if (q->penalty_points == 3 && !missed3) {
            select_mask_on_current(&sess, wrong_mask_for(q));
            missed3 = true;
        } else if (q->penalty_points == 2 && !missed2) {
            select_mask_on_current(&sess, wrong_mask_for(q));
            missed2 = true;
        } else {
            select_mask_on_current(&sess, correct_mask_for(q));
        }
    }
    DS_CHECK(missed5 && missed3 && missed2);
    ds_theory_session_submit(&sess);
    DS_CHECK(sess.total_penalty_points == 10);
    DS_CHECK(sess.five_point_errors == 1);
    DS_CHECK(!sess.failed_by_five_point_rule);
    DS_CHECK(sess.state == DS_THEORY_PASSED);

    /* 4d. 11 FP -> FAILED */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_EXAM, nullptr, 777U) == DS_OK);
    uint16_t target_fp = 0;
    for (uint16_t i = 0; i < sess.question_count; ++i) {
        DS_CHECK(ds_theory_session_goto(&sess, i));
        const ds_exam_question_t *q = &pack_b.questions[sess.order[i]];
        if (q->penalty_points <= 4 && target_fp < 11) {
            select_mask_on_current(&sess, wrong_mask_for(q));
            target_fp += q->penalty_points;
        } else {
            select_mask_on_current(&sess, correct_mask_for(q));
        }
    }
    DS_CHECK(target_fp >= 11);
    ds_theory_session_submit(&sess);
    DS_CHECK(sess.state == DS_THEORY_FAILED);
    DS_CHECK(sess.total_penalty_points >= 11);
    DS_CHECK(!sess.failed_by_five_point_rule);

    /* 4e. Timer expiration automatically submits the exam */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_EXAM, nullptr, 42U) == DS_OK);
    ds_theory_session_tick(&sess, 45.0f * 60.0f + 1.0f);
    DS_CHECK(sess.state == DS_THEORY_FAILED);
    DS_CHECK(sess.unanswered_count == 30);

    /* 5. Smart Study spaced-mastery prioritization, MISTAKES filter & mastery JSON round-trip */
    ds_theory_session_init(&sess);
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_LESSON, "ALL", 1U) == DS_OK);
    DS_CHECK(sess.question_count == 36);
    /* Intentionally miss question index 5, get index 0 right twice */
    DS_CHECK(ds_theory_session_goto(&sess, 5));
    const ds_exam_question_t *missed_q = &pack_b.questions[sess.order[5]];
    uint32_t missed_qid = missed_q->question_id;
    select_mask_on_current(&sess, wrong_mask_for(missed_q));
    DS_CHECK(!ds_theory_session_check_current(&sess));
    DS_CHECK(sess.checked[5] == 1 && sess.is_correct[5] == 0);

    /* Start a Smart Study session -> missed question MUST bubble up to index 0! */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_STUDY, "ALL", 99U) == DS_OK);
    DS_CHECK(pack_b.questions[sess.order[0]].question_id == missed_qid);

    /* Filter "MISTAKES" -> only the missed question should appear */
    DS_CHECK(ds_theory_session_start(&sess, &pack_b, DS_THEORY_MODE_STUDY, "MISTAKES", 99U) == DS_OK);
    DS_CHECK(sess.question_count == 1);
    DS_CHECK(pack_b.questions[sess.order[0]].question_id == missed_qid);

    /* Mastery JSON round-trip */
    char mjson[8192];
    size_t mlen = ds_theory_session_write_mastery_json(&sess, mjson, sizeof(mjson));
    DS_CHECK(mlen > 10);

    ds_theory_session_t sess2 = {};
    ds_theory_session_init(&sess2);
    ds_theory_session_load_mastery_json(&sess2, mjson, mlen);
    DS_CHECK(sess2.mastery_count == 1);
    DS_CHECK(sess2.mastery[0].question_id == missed_qid);
    DS_CHECK(sess2.mastery[0].wrong_count == 1);
    DS_CHECK(sess2.mastery[0].streak == 0);

    /* Answer the missed question correctly twice in MISTAKES review -> mastered_count becomes 1 */
    for (int rep = 0; rep < 2; ++rep) {
        DS_CHECK(ds_theory_session_start(&sess2, &pack_b, DS_THEORY_MODE_STUDY, "MISTAKES", (uint32_t)(10 + rep)) == DS_OK);
        DS_CHECK(sess2.question_count == 1);
        DS_CHECK(pack_b.questions[sess2.order[0]].question_id == missed_qid);
        select_mask_on_current(&sess2, correct_mask_for(missed_q));
        DS_CHECK(ds_theory_session_check_current(&sess2));
    }
    DS_CHECK(ds_theory_session_mastered_count(&sess2, &pack_b) == 1);

    /* 6. State JSON serialization for web shell UI (Russian UTF-8 check included) */
    char sjson[16384];
    size_t slen = ds_theory_session_write_state_json(&sess2, DS_LANG_RU, sjson, sizeof(sjson));
    DS_CHECK(slen > 100 && slen < sizeof(sjson));
    DS_CHECK(strstr(sjson, "\"loaded\":true") != nullptr);
    DS_CHECK(strstr(sjson, "\"country\":\"DE\"") != nullptr);
    DS_CHECK(strstr(sjson, "\"category\":\"B\"") != nullptr);
    DS_CHECK(strstr(sjson, "\"topics\":[") != nullptr);
    DS_CHECK(strstr(sjson, "\"items\":[") != nullptr);
    DS_CHECK(strstr(sjson, "\"q\":{") != nullptr);

    ds_theory_pack_free(&pack_b);
}
