# Theory Exam Packs (`TheoryExamPack`)

This directory hosts external, modular theoretical exam packs organized by ISO 3166-1 alpha-2 country code and license category:

```text
assets/exams/<ISO>/<category>/pack.json
```

For example:
- `assets/exams/DE/B/pack.json` (Germany — StVO/FeV, Category B, 36 questions, implemented in v0.7.0)
- `assets/exams/DE/AM/pack.json`, `BE/pack.json`, `C/pack.json`, `D/pack.json`, `L/pack.json` (Germany — StVO/FeV, 24 questions each, implemented in v0.7.0)
- `assets/exams/FI/B/pack.json` (Finland — Tieliikennelaki, future country pack)
- `assets/exams/RU/B/pack.json` (Russia — PDD RF, future country pack)

The JSON schema and C23 loader/exam engine are defined in `src/exam/exam_pack.h` and `src/exam/exam_pack.c` so new country packs can be added without recompiling the C23 engine. Regenerate and verify the German packs with `python3 tools/exam-gen/build_exam_packs.py --verify`.
