## RETRIEVAL EVALUATION

The retrieval system is evaluated against a predefined **gold set** of natural-language queries and their expected code chunks. This evaluation measures whether the system retrieves the expected code elements and how highly they appear in the ranked results.

The evaluation utilities are implemented in `testing/retrieval-metrics.h`, and the ground-truth dataset is stored in `gold-set.json`.

### Ground-truth dataset

Each gold-set entry contains:

- `q`: a natural-language query.
- `expected`: one or more code chunks that should be returned for that query.

Example:

```json
[
  {
    "q": "How is a protocol name in text converted into an enum value, ignoring case?",
    "expected": ["ns::URL::stringToEnum"]
  },
  {
    "q": "What is returned when the protocol of a URL is not recognized?",
    "expected": ["ns::URL::stringToEnum", "ns::URL::parsing"]
  }
]
```

An expected result can be represented by a qualified name string, or by an object specifying both its name and chunk kind:

```json
{
  "q": "How is a protocol name converted into an enum value?",
  "expected": [
    { "name": "ns::URL::stringToEnum", "kind": "function" }
  ]
}
```

When `kind` is omitted, it defaults to `function`. A retrieved chunk matches an expected result only if **both** its `qualified_name` and `kind` match exactly. Each expected entry is counted at most once, even if the retrieved results contain duplicates.

## Evaluation metrics

Metrics are computed independently for **K = 1, 3, 5, and 10**, where K is the maximum number of top-ranked results considered. If fewer than K results are available, all available results are considered.

### Recall@K

Recall@K measures the fraction of expected chunks found within the first K results:

$$
\mathrm{Recall@K} = \frac{\text{Number of expected chunks found in top K}}{\text{Total number of expected chunks}}
$$

For example, if two chunks are expected and only one appears in the top result, Recall@1 is `0.5`. If both appear within the top three results, Recall@3 is `1.0`.

In the current implementation, a query with no expected chunks receives a recall of `0.0`.

### Hit Rate@K

A query is considered a **hit** if at least one expected chunk appears within the top K results:

$$
\mathrm{Hit@K}(q) =
\begin{cases}
1 & \text{if at least one expected chunk is found in top K} \\
0 & \text{otherwise}
\end{cases}
$$

The overall hit rate is the mean across all $N$ gold-set queries:

$$
\mathrm{HitRate@K} = \frac{1}{N}\sum_{q=1}^{N}\mathrm{Hit@K}(q)
$$

Hit Rate@K indicates whether retrieval finds **any** relevant chunk, but does not measure whether it finds **all** expected chunks.

### Mean Reciprocal Rank (MRR@K)

MRR@K measures how highly the **first expected chunk** appears in the retrieved ranking. The reciprocal rank for a query is:

$$
\mathrm{RR@K}(q) =
\begin{cases}
\frac{1}{r_q} & \text{if an expected chunk is found in top K} \\
0 & \text{otherwise}
\end{cases}
$$

Here, $r_q$ is the **1-based rank** of the highest-ranked matching chunk. MRR@K is the average reciprocal rank across all $N$ queries:

$$
\mathrm{MRR@K} = \frac{1}{N}\sum_{q=1}^{N}\mathrm{RR@K}(q)
$$

Examples:

| Rank of first matching chunk | Reciprocal rank |
| --- | ---: |
| 1 | 1.000 |
| 2 | 0.500 |
| 3 | 0.333 |
| 5 | 0.200 |
| Not found within K | 0.000 |

Unlike Recall@K, MRR@K only considers the position of the **first** relevant result.

### Normalized Discounted Cumulative Gain (NDCG@K)

NDCG@K measures ranking quality by considering both the relevance of retrieved results and their positions.

Unlike MRR@K, which considers only the first relevant result, NDCG@K accounts for **all relevant chunks retrieved within the top K positions**, assigning greater importance to those appearing earlier in the ranking.

The Discounted Cumulative Gain (DCG@K) is defined as:

$$
\mathrm{DCG@K} = \sum_{r=1}^{K} \frac{rel_r}{\log_2(r+1)}
$$

where:

- r is the 1-based rank of a retrieved chunk.
- rel_r is its binary relevance (1 if it matches an expected chunk, 0 otherwise).
- The logarithmic denominator reduces the contribution of relevant chunks at lower positions.

To normalize the score, the Ideal Discounted Cumulative Gain (IDCG@K) assumes that the expected chunks occupy the highest possible positions:

$$
\mathrm{IDCG@K} = \sum_{r=1}^{\min(K, |E|)} \frac{1}{\log_2(r+1)}
$$

where |E| is the number of expected chunks for the current query.

The normalized score is:

$$
\mathrm{NDCG@K} =
\begin{cases}
\frac{\mathrm{DCG@K}}{\mathrm{IDCG@K}} & \text{if } \mathrm{IDCG@K} > 0 \\
0 & \text{otherwise}
\end{cases}
$$

NDCG@K ranges from **0 to 1**:

- **1.0**: The ranking is ideal within the evaluated top K positions.
- **0.0**: No expected chunks are retrieved within the top K results (or there are no expected chunks).
- **Between 0 and 1**: Relevant chunks are retrieved, but their ranking is not ideal.

The overall NDCG@K is the mean of the per-query NDCG@K scores across the gold set.

> **Implementation note:** This formulation assumes binary relevance and that duplicate retrieved chunks do not contribute more than once to DCG. The IDCG formula is appropriate under these assumptions.

### Evaluation pipeline

The `run_evaluation()` function performs the following steps:

1. **Load the gold set.** `load_gold()` parses the JSON file into `GoldItem` entries. An unreadable file or malformed data causes an exception. An empty gold set produces a message and ends the evaluation.
2. **Start the embedding service.** A `ScopedService` guard manages the embedding service during the retrieval phase.
3. **Retrieve results.** Each query is passed once to `CodeSearcher::search()` with `k_max = 10`. The ranked results are saved and reused for smaller K values, avoiding repeated searches.
4. **Stop the embedding service.** The `ScopedService` guard goes out of scope after retrieval and before metric computation.
5. **Evaluate each query.** `evaluate_one()` checks the first K results for exact matches on qualified name and chunk kind, returning recall, hit, MRR, and the 1-based rank of each expected chunk (`0` if absent from top K). If NDCG is implemented in the evaluator, it is computed from the ranked relevance values and the ideal ranking.
6. **Print diagnostics.** For each query, the evaluation prints the ground-truth names and retrieved chunk names. When no expected chunk is found in the top five results, it prints a `FAIL@5` diagnostic with the expected chunks and the top-five retrieved chunks, including their kinds and scores.
7. **Aggregate metrics.** The per-query values are averaged over all gold-set queries and printed for each K.

The retrieval step is equivalent to:

```cpp
const std::vector<size_t> ks = {1, 3, 5, 10};
const size_t k_max = ks.back();

{
    ScopedService guard(manager, embedder_service);
    for (const auto& g : gold) {
        all_hits.push_back(code_searcher.search(g.q, k_max));
    }
}
```

### Example results

An example evaluation produced the following aggregate metrics:

```text
k= 1 recall=0.955 hit=1.000 mrr=1.000
k= 3 recall=1.000 hit=1.000 mrr=1.000
k= 5 recall=1.000 hit=1.000 mrr=1.000
k=10 recall=1.000 hit=1.000 mrr=1.000
```

**Interpretation:**

- At **K = 1**, every evaluated query has an expected chunk at rank 1 (`Hit Rate@1 = 1.000`, `MRR@1 = 1.000`). However, some queries expect multiple chunks, so the average Recall@1 is `0.955` rather than `1.000`.
- At **K = 3**, all expected chunks are retrieved for every evaluated query (`Recall@3 = 1.000`).
- Increasing K to **5 or 10** does not improve the reported metrics for this evaluation run.

These results describe performance **on the evaluated gold set**. They do not, by themselves, establish performance on unseen queries or other codebases. In particular, a high hit rate does not guarantee complete retrieval when queries have multiple expected chunks; Recall@K captures that distinction.

> **Note:** The example output predates the addition of NDCG@K and therefore does not report NDCG values. Add them only after obtaining actual results from the updated evaluator.

### Implementation reference

The evaluation logic is defined in `testing/retrieval-metrics.h`:

- `Expected`: qualified name and expected `ChunkKind`.
- `GoldItem`: natural-language query and list of expected chunks.
- `Metrics`: per-query recall, hit, MRR, and per-expected ranks.
- `load_gold()`: JSON parsing and validation.
- `evaluate_one()`: exact-match evaluation of a single query at K.
- `run_evaluation()`: retrieval orchestration, diagnostics, and aggregate reporting.
