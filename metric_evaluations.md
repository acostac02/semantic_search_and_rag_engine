Results of the tests executed during the project lifetime

Section format: date - current features - evaluation - comments

29/12/2026

## Features

- C++ code chunking with tree-sitter, chunk actually include function, declaration (actually turned off), class (class and struct), variables and macro.
- Local embeddings (`qwen3-embedding:4b`), Llm (`qwen3.5:4b`) and vector search on Qdrant.
- Unique chunk IDs: generated with `Fowler–Noll–Vo hash function`, ashing in sequence file path, qualified name and text.
- Docker Compose services managed by the application (Qdrant never stopped by application).
- Retrieval evaluation on a gold set (Recall, Hit, MRR, nDCG), see docs/retrieval-evaluations.md for more info.


## Evaluation

Measures how retrieval quality changes across embedding strategies: single vector
with different text concatenations, and weighted named vectors.

### Setup

- **Dataset:** [LevelDB](https://github.com/google/leveldb) @ `2946558` (BSD 3-Clause)
- **Excluded:** tests, benchmarks, third-party code
- **Indexed chunks:** `<n>`
- **Queries:** 24
- **Embedding model:** `qwen3-embedding:4b`
- **Query instruction:** `Instruct: Given a code search query, retrieve relevant code snippets\nQuery: <query>`

### Single vector

| ID | Embedded text per chunk               |
| -- | ------------------------------------- |
| S1 | relative path + qualified_name + text |
| S2 | qualified_name + text                 |
| S3 | text                                  |

| ID | Hit@1 | Recall@5 | Recall@10 | MRR@10 | nDCG@10 |
| -- | ----- | -------- | --------- | ------ | ------- |
| S1 |       |          |           |        |         |
| S2 |       |          |           |        |         |
| S3 |       |          |           |        |         |

### Multi vector

Named vectors: `text` and `qualified_name`.Score: `(t_w * t_score + q_w * q_score) / (t_w + q_w)`Candidates per channel: `<N>`

- **M1:** a score missing from one channel counts as 0.
- **M2:** missing scores are computed locally (cosine similarity) before weighting.

| ID | t_w | q_w | Hit@1 | Recall@5 | Recall@10 | MRR@10 | nDCG@10 |
| -- | --- | --- | ----- | -------- | --------- | ------ | ------- |
| M1 | 0.8 | 0.2 |       |          |           |        |         |
| M1 | 0.7 | 0.3 |       |          |           |        |         |
| M1 | 0.5 | 0.5 |       |          |           |        |         |
| M2 | 0.8 | 0.2 |       |          |           |        |         |
| M2 | 0.7 | 0.3 |       |          |           |        |         |
| M2 | 0.5 | 0.5 |       |          |           |        |         |

### Comparison

| Configuration           | Hit@1 | Recall@10 | MRR@10 | nDCG@10 | Avg. latency |
| ----------------------- | ----- | --------- | ------ | ------- | ------------ |
| Best single (`<ID>`)  |       |           |        |         |              |
| Best M1 (`<weights>`) |       |           |        |         |              |
| Best M2 (`<weights>`) |       |           |        |         |              |

> Note: weights are selected and evaluated on the same 24 queries, so the best
> multi-vector results may be optimistic.
