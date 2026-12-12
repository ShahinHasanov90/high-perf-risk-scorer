# High-Performance Risk Scorer

![C11](https://img.shields.io/badge/C-C11-blue.svg)
![CMake](https://img.shields.io/badge/build-CMake-brightgreen.svg)
![License](https://img.shields.io/badge/license-Apache%202.0-blue.svg)

Customs declaration risk scoring engine written in C11. Single-threaded, streaming two-pass CSV pipeline with rule-based scoring and configurable weights. Measured end-to-end throughput: **636K declarations/sec** (1M rows, single core, 2.30 GHz cloud Xeon) (see [Performance](#performance) for setup and how to reproduce).

## Architecture

```
+----------------+    +-----------------+    +-----------------+    +---------------+
|  Rule Engine   | -> | Feature         | -> | Score           | -> | Output        |
|  (rules.c)     |    | Extractor       |    | Aggregator      |    | Writer        |
|                |    | (parser.c)      |    | (scorer.c)      |    | (main.c)      |
+----------------+    +-----------------+    +-----------------+    +---------------+
        |                     |                      |
        v                     v                      v
  +-----------+        +------------+         +------------+
  | Config    |        | Hashmap    |         | Statistics |
  | (config.c)|        | (hashmap.c)|         | (stats.c)  |
  +-----------+        +------------+         +------------+
```

### Components

- **Rule Engine** -- Evaluates individual risk rules (price deviation, weight anomaly, first-time entity, route frequency, HS code tier)
- **Feature Extractor** -- Streaming CSV parser with quoted field handling
- **Score Aggregator** -- Computes weighted composite risk scores and classifies declarations
- **Output Writer** -- Writes scored results in CSV format
- **Config** -- YAML-like configuration for rule weights, thresholds, and toggles
- **Hashmap** -- Open-addressing hash table for entity lookup and historical baselines
- **Statistics** -- Online mean/variance (Welford's) and percentile estimation (P2 algorithm)

## Performance

End-to-end numbers from `risk_scorer` itself (its `CLOCK_MONOTONIC` timers, file I/O included):

- **Pass 1**: read + parse CSV + build baselines
- **Pass 2**: read + parse CSV + score + write the output CSV
- **End-to-end**: declarations / (pass 1 + pass 2 time)

| Rows | Pass 1 (decl/s) | Pass 2 (decl/s) | End-to-end time (s) | End-to-end (decl/s) | Peak RSS (MB) |
|---:|---:|---:|---:|---:|---:|
| 100,000 | 2,040,816 | 800,000 | 0.177 | 564,972 | 10.1 |
| 1,000,000 | 2,217,295 | 881,834 | 1.572 | 636,132 | 9.9 |
| 5,000,000 | 2,217,295 | 916,422 | 7.736 | 646,329 | 9.9 |

Setup:

- **Hardware**: Intel Xeon @ 2.30GHz, 4 vCPU, cloud VM (KVM). Shared, so expect some run-to-run variance.
- **Threads**: single-threaded (the scorer uses one core).
- **Compiler**: GCC 13.3.0, repo Release flags `-O3 -DNDEBUG -march=native`.
- **Input**: synthetic declarations from `bench/generate_data.py` (seed 12345, 8 columns, ~53 bytes/row).
- **Method**: median of 5 runs per size; peak RSS from one extra run. The timer prints 1 ms resolution, so the 100,000-row pass figures are only accurate to a few percent.

Reproduce:

```bash
make bench                                   # 100K, 1M, 5M rows, 5 runs each
make bench BENCH_ROWS="1000000" BENCH_RUNS=9 # custom sizes / runs
```

Memory stays at about 10 MB regardless of input size, because records are streamed line by line (`fgets`) and only per-entity, per-route and per-HS-code baselines are kept.

## Build Instructions

### Prerequisites

- C11-compatible compiler (GCC 7+, Clang 5+)
- CMake 3.14+
- Python 3.8+ (for benchmark data generation)

### Build with CMake

```bash
# Release build (optimized)
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)

# Debug build (with sanitizers)
mkdir build-debug && cd build-debug
cmake -DCMAKE_BUILD_TYPE=Debug ..
make -j$(nproc)
```

### Build with Make (convenience wrapper)

```bash
make build          # Release build (-O3 -march=native)
make debug          # Debug build
make test           # Run all tests
make bench          # Generate data and run benchmark (median of 5 runs)
make clean          # Clean build artifacts
```

## Usage

### Basic Usage

```bash
# Score declarations from CSV file
./build/risk_scorer -i declarations.csv -o scored_output.csv

# Use custom configuration
./build/risk_scorer -i declarations.csv -o scored_output.csv -c config/default_rules.conf

# Verbose output with timing
./build/risk_scorer -i declarations.csv -o scored_output.csv -v

# Show help
./build/risk_scorer -h
```

### Input CSV Format

```csv
decl_id,entity_id,hs_code,declared_value,declared_weight,origin,destination,route
D001,E100,8471.30,15000.00,250.5,CN,US,CN-US
D002,E200,6204.62,800.00,12.3,BD,DE,BD-DE
```

### Output CSV Format

```csv
decl_id,composite_score,risk_level,price_dev,weight_anom,first_time,route_freq,hs_tier
D001,0.72,HIGH,0.85,0.60,0.00,0.65,0.80
D002,0.23,LOW,0.10,0.15,1.00,0.20,0.10
```

### Configuration

Edit `config/default_rules.conf` to customize rule weights and thresholds:

```ini
[weights]
price_deviation = 0.30
weight_anomaly = 0.20
first_time_entity = 0.15
route_frequency = 0.15
hs_code_risk_tier = 0.20

[thresholds]
low = 0.25
medium = 0.50
high = 0.75
```

## Docker

```bash
docker build -t risk-scorer .
docker run -v $(pwd)/data:/data risk-scorer -i /data/input.csv -o /data/output.csv
```

## Testing

```bash
make test
# Or directly:
./build/test_runner
```

## License

Apache License 2.0. See [LICENSE](LICENSE) for details.
