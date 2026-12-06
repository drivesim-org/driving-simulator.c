/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Multilingual version history ("What's new") */

#ifndef DRIVESIM_I18N_CHANGELOG_H
#define DRIVESIM_I18N_CHANGELOG_H

#include "core/types.h"
#include "i18n/i18n.h"

typedef struct {
    const char *version;
    const char *date;
    const char *title[DS_LANG_COUNT];
    const char *body[DS_LANG_COUNT];
} ds_changelog_entry_t;

size_t ds_changelog_count(void);
const ds_changelog_entry_t *ds_changelog_get(size_t index);

#endif /* DRIVESIM_I18N_CHANGELOG_H */
