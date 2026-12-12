# Theory Exam Packs (`TheoryExamPack`)

This directory hosts external, modular theoretical exam packs organized by ISO 3166-1 alpha-2 country code and license category:

```text
assets/exams/<ISO>/<category>/pack.json
```

For example:
- `assets/exams/DE/B/pack.json` (Germany — StVO, Category B, planned for v0.7.0)
- `assets/exams/FI/B/pack.json` (Finland — Tieliikennelaki)
- `assets/exams/RU/B/pack.json` (Russia — PDD RF)

The binary/JSON schema is defined in `src/exam/exam_pack.h` so new country packs can be added without recompiling the C23 engine.
