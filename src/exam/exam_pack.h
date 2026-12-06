/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Modular TheoryExamPack data interface (hook for v0.7.0) */

#ifndef DRIVESIM_EXAM_PACK_H
#define DRIVESIM_EXAM_PACK_H

#include "core/types.h"
#include "i18n/i18n.h"
#include "rules/license_cat.h"

#define DS_EXAM_MAX_CHOICES 6

typedef enum : uint8_t {
    DS_EXAM_MEDIA_NONE = 0,
    DS_EXAM_MEDIA_SIGN_CODE = 1, /* References country sign catalog, e.g. "DE:206" */
    DS_EXAM_MEDIA_IMAGE = 2, /* Static illustration under assets/exams/<ISO>/media/ */
    DS_EXAM_MEDIA_SCENE_3D = 3, /* Interactive 3D intersection scenario reference */
} ds_exam_media_kind_t;

typedef struct {
    const char *text[DS_LANG_COUNT];
    bool is_correct;
} ds_exam_choice_t;

typedef struct {
    uint32_t question_id;
    const char *topic_code;
    const char *law_ref; /* e.g. "StVO § 8 Abs. 1" */
    uint8_t penalty_points; /* e.g. German Fehlerpunkte (2..5) */
    ds_exam_media_kind_t media_kind;
    const char *media_ref;
    const char *prompt[DS_LANG_COUNT];
    const char *explanation[DS_LANG_COUNT];
    uint8_t choice_count;
    ds_exam_choice_t choices[DS_EXAM_MAX_CHOICES];
} ds_exam_question_t;

typedef struct {
    char country_iso[4];
    ds_license_cat_id_t license_category;
    uint16_t time_limit_minutes;
    uint16_t max_penalty_points_to_pass;
    uint16_t questions_per_exam;
    size_t total_questions;
    const ds_exam_question_t *questions;
} ds_theory_exam_pack_t;

#endif /* DRIVESIM_EXAM_PACK_H */
