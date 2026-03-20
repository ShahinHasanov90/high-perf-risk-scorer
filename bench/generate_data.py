#!/usr/bin/env python3
"""
generate_data.py -- Generate synthetic customs declaration CSV data for benchmarking.

Produces realistic-looking declaration records with controllable distributions
for testing the risk scoring engine.

Usage:
    python3 generate_data.py --rows 100000 --output bench/test_data.csv
    python3 generate_data.py --rows 1000000 --output bench/large_data.csv --seed 42
"""

import argparse
import csv
import random
import sys


# HS codes with descriptions (subset for realistic data)
HS_CODES = [
    "0701.10", "0702.00", "0803.90", "0901.11",  # Agriculture
    "2710.19", "2711.11",                          # Petroleum
    "2933.39", "3004.90",                          # Chemicals/pharma
    "3926.90", "4202.11",                          # Plastics/leather
    "5209.42", "6104.43", "6204.62", "6302.60",   # Textiles
    "6403.99", "6404.11",                          # Footwear
    "7113.19", "7108.13",                          # Precious metals
    "8471.30", "8473.30", "8517.12", "8528.72",   # Electronics
    "8703.23", "8704.21",                          # Vehicles
    "9018.19", "9030.33",                          # Instruments
    "9301.20",                                      # Arms
    "9503.00", "9504.50",                          # Toys
]

# Price ranges per HS code chapter (first 2 digits)
PRICE_RANGES = {
    "07": (50, 500),
    "08": (100, 800),
    "09": (200, 2000),
    "27": (5000, 50000),
    "29": (1000, 10000),
    "30": (500, 25000),
    "39": (100, 3000),
    "42": (200, 5000),
    "52": (300, 3000),
    "61": (500, 8000),
    "62": (500, 8000),
    "63": (200, 2000),
    "64": (300, 5000),
    "71": (5000, 100000),
    "84": (1000, 50000),
    "85": (500, 30000),
    "87": (5000, 80000),
    "90": (1000, 20000),
    "93": (2000, 50000),
    "95": (100, 2000),
}

# Countries
ORIGINS = ["CN", "BD", "VN", "IN", "TH", "ID", "MY", "PK", "TR", "MX",
           "KR", "JP", "TW", "DE", "IT", "US", "BR", "PL", "CZ", "RO"]

DESTINATIONS = ["US", "DE", "GB", "FR", "NL", "JP", "AU", "CA", "IT", "ES",
                "BE", "SE", "CH", "AT", "DK", "NO", "FI", "IE", "SG", "HK"]


def generate_entity_id(rng, num_entities=500):
    """Generate an entity ID from a pool of fixed size."""
    return f"E{rng.randint(1, num_entities):05d}"


def get_price_range(hs_code):
    """Get price range for an HS code based on its chapter."""
    chapter = hs_code[:2]
    return PRICE_RANGES.get(chapter, (100, 10000))


def generate_row(rng, row_id):
    """Generate a single declaration row."""
    hs_code = rng.choice(HS_CODES)
    price_lo, price_hi = get_price_range(hs_code)

    # Most declarations are normal; ~5% are anomalous
    is_anomaly = rng.random() < 0.05

    if is_anomaly:
        # Anomalous: extreme price deviation
        if rng.random() < 0.5:
            declared_value = round(rng.uniform(price_lo * 0.01, price_lo * 0.2), 2)
        else:
            declared_value = round(rng.uniform(price_hi * 2, price_hi * 10), 2)
        declared_weight = round(rng.uniform(0.1, 50000.0), 1)
    else:
        declared_value = round(rng.uniform(price_lo, price_hi), 2)
        declared_weight = round(rng.uniform(1.0, 5000.0), 1)

    origin = rng.choice(ORIGINS)
    destination = rng.choice(DESTINATIONS)

    # Avoid same origin and destination
    while destination == origin:
        destination = rng.choice(DESTINATIONS)

    route = f"{origin}-{destination}"
    entity_id = generate_entity_id(rng)
    decl_id = f"D{row_id:08d}"

    return [decl_id, entity_id, hs_code, f"{declared_value:.2f}",
            f"{declared_weight:.1f}", origin, destination, route]


def main():
    parser = argparse.ArgumentParser(
        description="Generate synthetic customs declaration CSV data."
    )
    parser.add_argument("--rows", type=int, default=100000,
                        help="Number of rows to generate (default: 100000)")
    parser.add_argument("--output", type=str, default="bench/test_data.csv",
                        help="Output CSV file path")
    parser.add_argument("--seed", type=int, default=12345,
                        help="Random seed for reproducibility")
    args = parser.parse_args()

    rng = random.Random(args.seed)

    print(f"Generating {args.rows:,} declarations to {args.output}...")

    with open(args.output, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["decl_id", "entity_id", "hs_code", "declared_value",
                          "declared_weight", "origin", "destination", "route"])

        for i in range(1, args.rows + 1):
            writer.writerow(generate_row(rng, i))

            if i % 100000 == 0:
                print(f"  {i:,} rows generated...")

    print(f"Done. Output: {args.output} ({args.rows:,} rows)")


if __name__ == "__main__":
    main()
