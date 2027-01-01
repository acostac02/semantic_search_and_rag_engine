# Semantic Code Search & RAG Engine

AST-aware **Semantic Code Search and Retrieval-Augmented Generation (RAG)** engine written in C++.

Instead of relying on naive text or line-based splitting, this engine parses your codebase into syntactically
meaningful units (functions, methods, classes, structs), generates dense vector embeddings for each code chunk,
stores them in **Qdrant**, and enables natural-language Q&A over your repository.

---

## PIPELINE

The system operates in two main phases: **Indexing** and **Semantic Querying (RAG)**.

```text
[ Indexing Pipeline ]
Source Code (.cpp, .h, ...)
       │
       ▼
Tree-sitter AST Parser ──► Extracts semantic chunks (Functions, Classes, Metadata)
       │
       ▼
  Embedding Model      ──► Converts code chunks into dense vector embeddings
       │
       ▼
   Qdrant Vector DB    ──► Stores vectors + textual & structural payload

[ Query & RAG Pipeline ]
User Query ("Which function handles payments in the app?")
       │
       ▼
  Embedding Model      ──► Encodes query into the same vector space
       │
       ▼
   Qdrant Retrieval    ──► Finds top-K most relevant code chunks via cosine similarity
       │
       ▼
   Generative LLM      ──► Synthesizes an accurate, grounded answer with code references
```

### 1. AST-Based Code Chunking

Using **Tree-sitter**, the engine builds a Concrete Syntax Tree (CST) for each source file and recursively extracts
self-contained logical blocks (`Chunk`):

* **Structural Awareness:** Preserves complete function definitions, class/struct bodies, and hierarchical scopes
  (e.g., `namespace::ClassName::methodName`).
* **Rich Metadata Payload:** Every chunk stores its `file_path`, `kind` (Function, Class), `name`, `qualified_name`,
  exact byte offsets, line numbers (`start_line` – `end_line`), and raw source `text`.

### 2. Vector Embedding & Qdrant Storage

Each extracted code chunk is passed through an **Embedding Model** to capture its semantic intent. The resulting vector
is upserted into **Qdrant** alongside its full metadata payload, enabling both pure vector search and filtered hybrid
queries (e.g., filtering by file path or symbol type).

### 3. Natural Language Retrieval & Generation (RAG)

When a developer asks a question—such as *"Which function handles payments in the app?"*:

1. The natural language query is converted into a vector embedding.
2. **Qdrant** retrieves the closest matching functions and classes from the codebase.
3. The retrieved code snippets and file locations are injected as context into a **Generative LLM**, producing a precise
   explanation backed by the actual source code.

---

## Tech Stack

* **Core & Parsing:** C++17/20, [Tree-sitter](https://github.io)
* **Vector Database:** [Qdrant](https://qdrant.tech)
* **Embedding Model:** **Qwen3-Embedding-4B**
* **Generative LLM (RAG):** **Qwen-4B**

---

## Roadmap

- Tree-sitter C++ parser wrapper with RAII memory management;
- Recursive AST visitor for functions, declarations, classes, file headers, variables and macro;
- Batch embedding generation pipeline, already inserted embeddings are skipped by checking the point id (unique, computed on chunk fields);
- Qdrant REST/gRPC client integration for vector & payload upsert, collection existence ensuring and collection points id;
- Points retrieval from query and LLM output construction;
- IMPLEMENTED: metrics (recall, hits, mrr and ranks) //TO TEST BY BUILDING A GOLD SET

## PROJECT FOLDERS:

src/ 
├── files/        # discovery: discover_source_files, extension filters, ignore dirs 
├── parsing/      # from source files to chunks 
├── embedding/    # embedder client: text -> vector 
├── vectordb/     # Qdrant client: collection, upsert... 
├── indexing/     # orchestration: files -> parsing -> embedding -> vectordb 
├── search/       # (final research) query -> embedding -> vectordb.search -> results 
├── infrastructure/ #services management (for now only docker) 
├── testing/      # development-along tests 
└── main.cpp \

--

## DOCKER SERVICES

he project uses **Docker Compose** to run the vector database and local AI models in isolated containers, avoiding port conflicts with any host-installed Ollama instance (`11434`).

| Service                  | Container        | Host Port | Role                                            |
| :----------------------- | :--------------- | :-------- | :---------------------------------------------- |
| **Qdrant**         | `qdrant`       | `6333`  | Vector database for semantic search and storage |
| **Ollama (Embed)** | `ollama-embed` | `11435` | Embedding generation (`qwen3-embedding:4b`)   |
| **Ollama (LLM)**   | `ollama-llm`   | `11436` | Text generation (`qwen3.5:4b`)                |

* **Automated Lifecycle:** `ServiceManager` automatically starts required containers (`docker compose up -d`) and polls their health endpoints (`/healthz`, `/`) before running tasks.
* **Resource Management:** Model containers can be stopped individually after execution to free RAM/VRAM while keeping Qdrant running.

---

## Retrieval Evaluation

## Retrieval Evaluation

The retrieval system is evaluated against a predefined gold set of natural-language queries and expected code chunks extracted from [google/leveldb](https://github.com/google/leveldb).

Performance is measured using four metrics:

- **Recall@K**: Fraction of expected chunks retrieved.
- **Hit Rate@K**: Percentage of queries with at least one relevant result.
- **MRR@K**: Average reciprocal rank of the first relevant result.
- **NDCG@K**: Normalized Discounted Cumulative Gain, accounting for the rank position of relevant results.

Evaluation is performed at `K = {1, 3, 5, 10}`.

Gold set queries, evaluation outputs, and the third-party license notice for the indexed LevelDB codebase are available under [`evaluations/`](evaluations/) (see [`evaluations/LICENSE-leveldb.txt`](evaluations/LICENSE-leveldb.txt)).

For detailed information about the evaluation methodology, ground-truth dataset, and experimental results, see [Retrieval Evaluations](evaluation/retrieval-evaluation.md)

For experimental results, see [Retrieval evaluations results](evaluation/results.md).

For all the retrieval results (expected, retrieved, fails) see the json files under evaluation/evaluation_results folder.

---



## NOTES

Before implementing parsing for all the oop, the project will first use only c++.
