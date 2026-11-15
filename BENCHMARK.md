# User dictionary cache benchmark

Compare the two production `userdb` backends on the same engine revision:

| Engine build | Registered `userdb` | What changes |
| --- | --- | --- |
| Default | `CachedLevelDb` | Reads populate record chunks on demand, under a per-database memory budget. |
| `-DRIME_USER_DICT_CACHE_ENABLED=0` (C++ compiler flag) | `LevelDb` | Reads go directly to LevelDB. |

Both builds use the same `UserDictionary` lookup and learning code. The benchmark
opens `userdb` through the registry and labels the backend it actually received.
`TextDb` runs as a control and does not use either LevelDB backend.

Run the comparison on Linux with CMake, the normal engine test dependencies,
Bash and Python installed:

```sh
bash benchmark_compare.sh --json
# Reuse the two builds; take ten fresh processes per memory measurement.
bash benchmark_compare.sh --skip-build --mem-repeats 10
```

The script enables `BUILD_USER_DICT_BENCHMARK` and stderr logging, runs the
otherwise disabled benchmarks, and writes the raw logs and Markdown report to
`build_bench/`. `--json` also writes `report.json`. `--no-mem` disables the
optional GNU time peak RSS measurement. Phase RSS is sampled separately on
Linux from `/proc/self/status` and is skipped when unavailable.

The LevelDB measurements cover lookup, update, batched update, dictionary load
and reload. The multi-database benchmark records RSS after opening databases,
loading dictionary metadata, and the first queries that fill cache chunks.
For a single smoke test in either build, from its `test` directory run:

```sh
./rime_test --gtest_also_run_disabled_tests \
  --gtest_filter=UserDictLdbQueryBench.DISABLED_BenchmarkLdbLookupNhm
```

The [previous benchmark results](https://github.com/SandyYuR/librime/blob/a0808155eac85ec6d573cc6b7691dc061d5fa091/BENCHMARK.md)
measured a sorted array built inside `UserDictionary`. They do not measure the
storage-level cache introduced by upstream in `9deaec20`.
