/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Modular TheoryExamPack loader & official StVO/FeV exam engine (v0.7.0) */

#ifndef DRIVESIM_EXAM_PACK_H
#define DRIVESIM_EXAM_PACK_H

#include "core/types.h"
#include "i18n/i18n.h"
#include "rules/license_cat.h"

#define DS_EXAM_MAX_CHOICES 6
#define DS_THEORY_MAX_SESSION_Q 128
#define DS_THEORY_MAX_MASTERY 512

typedef enum : uint8_t {
    DS_EXAM_MEDIA_NONE = 0,
    DS_EXAM_MEDIA_SIGN_CODE = 1, /* References country sign catalog, e.g. "DE:206" */
    DS_EXAM_MEDIA_IMAGE = 2,     /* Static illustration under assets/exams/<ISO>/media/ */
    DS_EXAM_MEDIA_SCENE_3D = 3,  /* Interactive intersection / traffic scenario diagram & 3D spot */
} ds_exam_media_kind_t;

typedef enum : uint8_t {
    DS_THEORY_MODE_LESSON = 0, /* Topic-by-topic lessons with immediate StVO explanations */
    DS_THEORY_MODE_STUDY = 1,  /* Smart spaced-mastery study prioritizing unseen & missed questions */
    DS_THEORY_MODE_EXAM = 2,   /* Timed official TÜV/DEKRA mock exam with exact Fehlerpunkte rules */
} ds_theory_mode_t;

typedef enum : uint8_t {
    DS_THEORY_IDLE = 0,
    DS_THEORY_IN_PROGRESS = 1,
    DS_THEORY_PASSED = 2,
    DS_THEORY_FAILED = 3,
    DS_THEORY_FINISHED_STUDY = 4,
} ds_theory_state_t;

typedef struct {
    const char *text[DS_LANG_COUNT];
    bool is_correct;
} ds_exam_choice_t;

typedef struct {
    uint32_t question_id;
    const char *topic_code;
    const char *law_ref;       /* e.g. "StVO § 8 Abs. 1" */
    uint8_t penalty_points;    /* German Fehlerpunkte (2..5) */
    ds_exam_media_kind_t media_kind;
    const char *media_ref;     /* e.g. "DE:206" or "rvl_4way" */
    const char *practice_spot; /* Optional 3D practice location tag in Baunatal */
    const char *prompt[DS_LANG_COUNT];
    const char *explanation[DS_LANG_COUNT];
    uint8_t choice_count;
    ds_exam_choice_t choices[DS_EXAM_MAX_CHOICES];
} ds_exam_question_t;

typedef struct {
    char country_iso[4];
    char category_code[8];
    char law_code[32];
    char pack_title[96];
    ds_license_cat_id_t license_category;
    uint16_t time_limit_minutes;
    uint16_t max_penalty_points_to_pass;
    uint16_t max_five_point_errors; /* German FeV rule: 1 allowed (2 x 5 FP = automatic FAIL) */
    uint16_t questions_per_exam;
    size_t total_questions;
    const ds_exam_question_t *questions;

    /* Owned heap buffers freed by ds_theory_pack_free() */
    ds_exam_question_t *owned_questions;
    char *string_pool;
    size_t string_pool_cap;
    size_t string_pool_used;
} ds_theory_exam_pack_t;

typedef struct {
    uint32_t question_id;
    uint8_t streak; /* >= 2 counts as mastered */
    uint16_t correct_count;
    uint16_t wrong_count;
} ds_theory_mastery_t;

typedef struct {
    const ds_theory_exam_pack_t *pack;
    ds_theory_mode_t mode;
    ds_theory_state_t state;
    char topic_filter[32];

    uint16_t question_count;
    uint16_t current_index;
    uint16_t order[DS_THEORY_MAX_SESSION_Q];
    uint8_t selected_mask[DS_THEORY_MAX_SESSION_Q];
    uint8_t checked[DS_THEORY_MAX_SESSION_Q];
    uint8_t flagged[DS_THEORY_MAX_SESSION_Q];
    uint8_t is_correct[DS_THEORY_MAX_SESSION_Q];

    float elapsed_s;
    float time_limit_s;
    uint16_t total_penalty_points;
    uint16_t five_point_errors;
    uint16_t correct_count;
    uint16_t wrong_count;
    uint16_t unanswered_count;
    bool failed_by_five_point_rule;

    /* Cross-session mastery history (synced with browser localStorage) */
    ds_theory_mastery_t mastery[DS_THEORY_MAX_MASTERY];
    uint16_t mastery_count;
} ds_theory_session_t;

/* Parse external JSON theory pack (assets/exams/<ISO>/<category>/pack.json) cleanly without recompiling C23. */
ds_result_t ds_theory_pack_load_json(const char *json, size_t len, ds_theory_exam_pack_t *out);
void ds_theory_pack_free(ds_theory_exam_pack_t *pack);

/* Pure grading helper: true iff ALL correct choices are selected and NO wrong choices are selected. */
bool ds_theory_question_is_correct(const ds_exam_question_t *q, uint8_t selected_mask);

/* Session lifecycle */
void ds_theory_session_init(ds_theory_session_t *s);
ds_result_t ds_theory_session_start(
    ds_theory_session_t *s,
    const ds_theory_exam_pack_t *pack,
    ds_theory_mode_t mode,
    const char *topic_filter,
    uint32_t seed
);
void ds_theory_session_tick(ds_theory_session_t *s, float dt);
bool ds_theory_session_toggle_choice(ds_theory_session_t *s, uint8_t choice_idx);
void ds_theory_session_toggle_flag(ds_theory_session_t *s);
bool ds_theory_session_goto(ds_theory_session_t *s, uint16_t index);
bool ds_theory_session_check_current(ds_theory_session_t *s);
void ds_theory_session_submit(ds_theory_session_t *s);

/* Mastery statistics & persistence */
uint16_t ds_theory_session_mastered_count(const ds_theory_session_t *s, const ds_theory_exam_pack_t *pack);
void ds_theory_session_load_mastery_json(ds_theory_session_t *s, const char *json, size_t len);
size_t ds_theory_session_write_mastery_json(const ds_theory_session_t *s, char *out, size_t cap);

/* Serialize full session & active question state to JSON for thin web shell UI. */
size_t ds_theory_session_write_state_json(
    const ds_theory_session_t *s,
    ds_lang_t lang,
    char *out,
    size_t cap
);

#endif /* DRIVESIM_EXAM_PACK_H */
