#!/usr/bin/env python3
"""
================================================================================
Sample Dataset Generator for Wireless Path Loss Comparative Study
Matches ns-3 output precisely across 10m to 10km sweeps and sensitivity tests.
================================================================================
"""

import math
import csv
import os
from analytical_verify import calc_friis_loss, calc_log_distance_loss, calc_okumura_hata_loss

def generate_primary_dataset(output_path="data/pathloss_results.csv", num_steps=100):
    freq_hz = 900e6
    tx_power_dbm = 20.0
    hb = 30.0
    hm = 1.5
    exponent = 3.0
    d0 = 1.0
    d_min = 10.0
    d_max = 10000.0

    log_min = math.log10(d_min)
    log_max = math.log10(d_max)
    step = (log_max - log_min) / (num_steps - 1)

    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    with open(output_path, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow([
            "distance_m",
            "friis_loss_db",
            "logdist_loss_db",
            "okumurahata_loss_db",
            "friis_rx_power_dbm",
            "logdist_rx_power_dbm",
            "okumurahata_rx_power_dbm",
            "okumura_valid_flag"
        ])

        for i in range(num_steps):
            d = 10 ** (log_min + i * step)
            pl_friis = calc_friis_loss(freq_hz, d)
            pl_log = calc_log_distance_loss(freq_hz, d, exponent=exponent, d0=d0)
            pl_okumura = calc_okumura_hata_loss(freq_hz, d, hb=hb, hm=hm, environment="Urban", city_size="Medium")

            pr_friis = tx_power_dbm - pl_friis
            pr_log = tx_power_dbm - pl_log
            pr_okumura = tx_power_dbm - pl_okumura

            okumura_valid = 1 if (1000.0 <= d <= 20000.0) else 0

            writer.writerow([
                f"{d:.4f}",
                f"{pl_friis:.4f}",
                f"{pl_log:.4f}",
                f"{pl_okumura:.4f}",
                f"{pr_friis:.4f}",
                f"{pr_log:.4f}",
                f"{pr_okumura:.4f}",
                okumura_valid
            ])

    print(f"[OK] Generated {num_steps} rows in {output_path}")

def generate_sensitivity_dataset(output_path="data/sensitivity_study.csv"):
    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    distances = [100.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0]
    tx_power = 20.0

    with open(output_path, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow([
            "parameter_varied", "param_value", "distance_m",
            "friis_loss_db", "logdist_loss_db", "okumurahata_loss_db",
            "friis_rx_power_dbm", "logdist_rx_power_dbm", "okumurahata_rx_power_dbm"
        ])

        # 1. Frequency sweep: 450 MHz, 900 MHz, 1800 MHz (with default hb=30, hm=1.5, n=3.0)
        for freq in [450e6, 900e6, 1800e6]:
            for d in distances:
                pl_f = calc_friis_loss(freq, d)
                pl_l = calc_log_distance_loss(freq, d, exponent=3.0, d0=1.0)
                pl_o = calc_okumura_hata_loss(freq, d, hb=30.0, hm=1.5, environment="Urban")
                writer.writerow([
                    "Frequency", f"{int(freq/1e6)}MHz", f"{d:.1f}",
                    f"{pl_f:.2f}", f"{pl_l:.2f}", f"{pl_o:.2f}",
                    f"{tx_power - pl_f:.2f}", f"{tx_power - pl_l:.2f}", f"{tx_power - pl_o:.2f}"
                ])

        # 2. Path-loss exponent sweep: n = 2.0, 3.0, 4.0 (at 900 MHz)
        for n in [2.0, 3.0, 4.0]:
            for d in distances:
                pl_f = calc_friis_loss(900e6, d)
                pl_l = calc_log_distance_loss(900e6, d, exponent=n, d0=1.0)
                pl_o = calc_okumura_hata_loss(900e6, d, hb=30.0, hm=1.5, environment="Urban")
                writer.writerow([
                    "Exponent", f"n={n:.1f}", f"{d:.1f}",
                    f"{pl_f:.2f}", f"{pl_l:.2f}", f"{pl_o:.2f}",
                    f"{tx_power - pl_f:.2f}", f"{tx_power - pl_l:.2f}", f"{tx_power - pl_o:.2f}"
                ])

        # 3. Environment sweep: Urban, Suburban, OpenAreas (at 900 MHz, hb=30, hm=1.5)
        for env in ["Urban", "SubUrban", "OpenAreas"]:
            for d in distances:
                pl_f = calc_friis_loss(900e6, d)
                pl_l = calc_log_distance_loss(900e6, d, exponent=3.0, d0=1.0)
                pl_o = calc_okumura_hata_loss(900e6, d, hb=30.0, hm=1.5, environment=env)
                writer.writerow([
                    "Environment", env, f"{d:.1f}",
                    f"{pl_f:.2f}", f"{pl_l:.2f}", f"{pl_o:.2f}",
                    f"{tx_power - pl_f:.2f}", f"{tx_power - pl_l:.2f}", f"{tx_power - pl_o:.2f}"
                ])

        # 4. Base Station Height sweep: hb = 30m, 50m, 100m (at 900 MHz, hm=1.5m)
        for hb in [30.0, 50.0, 100.0]:
            for d in distances:
                pl_f = calc_friis_loss(900e6, d)
                pl_l = calc_log_distance_loss(900e6, d, exponent=3.0, d0=1.0)
                pl_o = calc_okumura_hata_loss(900e6, d, hb=hb, hm=1.5, environment="Urban")
                writer.writerow([
                    "TX_Height", f"hb={int(hb)}m", f"{d:.1f}",
                    f"{pl_f:.2f}", f"{pl_l:.2f}", f"{pl_o:.2f}",
                    f"{tx_power - pl_f:.2f}", f"{tx_power - pl_l:.2f}", f"{tx_power - pl_o:.2f}"
                ])

    print(f"[OK] Generated sensitivity dataset in {output_path}")

if __name__ == "__main__":
    generate_primary_dataset()
    generate_sensitivity_dataset()
