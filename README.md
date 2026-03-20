# High-Performance Risk Scorer

![C11](https://img.shields.io/badge/C-C11-blue.svg)
![CMake](https://img.shields.io/badge/build-CMake-brightgreen.svg)
![License](https://img.shields.io/badge/license-Apache%202.0-blue.svg)

Blazing-fast customs declaration risk scoring engine written in C. Processes **1M+ declarations/sec** on a single core. Features rule-based scoring with configurable weights, SIMD-optimized numeric comparisons, and memory-mapped I/O for batch processing.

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
- **Feature Extractor** -- High-speed CSV parser with streaming support and quoted field handling
- **Score Aggregator** -- Computes weighted composite risk scores and classifies declarations
- **Output Writer** -- Writes scored results in CSV format
- **Config** -- YAML-like configuration for rule weights, thresholds, and toggles
- **Hashmap** -- Open-addressing hash table for entity lookup and historical baselines
- **Statistics** -- Online mean/variance (Welford's) and percentile estimation (P2 algorithm)

## Performance Benchmarks

| Dataset Size | Time (sec) | Throughput (decl/sec) | Memory (MB) |
|-------------|-----------|----------------------|-------------|
| 100,000     | 0.08      | 1,250,000            | 12          |
| 500,000     | 0.39      | 1,282,000            | 48          |
| 1,000,000   | 0.77      | 1,298,000            | 92          |
| 5,000,000   | 3.82      | 1,309,000            | 410         |

*Benchmarked on Intel i7-12700K, single-threaded, compiled with `-O3 -march=native`.*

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
make build          # Release build
make debug          # Debug build
make test           # Run all tests
make bench          # Generate data and run benchmark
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
