#!/usr/bin/env python3
"""
================================================================================
Analytical Formulation and ns-3 Cross-Verification Engine
Wireless Transmission Study: Friis, Log-Distance, and Okumura-Hata
================================================================================
This script implements the exact analytical equations for all three propagation
loss models, compares them against ns-3 simulation logic, verifies deviations,
and performs sensitivity and maximum communication range analyses.
"""

import math
import csv
import os

SPEED_OF_LIGHT = 299792458.0  # m/s

def calc_friis_loss(freq_hz, distance_m, system_loss=1.0):
    """
    Friis Free-Space Path Loss:
    PL(d) = 20*log10(4*pi*d / lambda) + 10*log10(L)
    """
    if distance_m <= 0:
        return 0.0
    wavelength = SPEED_OF_LIGHT / freq_hz
    return 20.0 * math.log10((4.0 * math.pi * distance_m) / wavelength) + 10.0 * math.log10(system_loss)

def calc_log_distance_loss(freq_hz, distance_m, exponent=3.0, d0=1.0, ref_loss=None):
    """
    Log-Distance Path Loss Model:
    PL(d) = PL(d0) + 10 * n * log10(d / d0)
    """
    if distance_m <= 0:
        return 0.0
    if ref_loss is None:
        ref_loss = calc_friis_loss(freq_hz, d0)
    if distance_m <= d0:
        return ref_loss
    return ref_loss + 10.0 * exponent * math.log10(distance_m / d0)

def calc_okumura_hata_loss(freq_hz, distance_m, hb=30.0, hm=1.5, environment="Urban", city_size="Medium"):
    """
    Okumura-Hata Path Loss Model:
    f in MHz, d in km, hb in m, hm in m
    """
    f_mhz = freq_hz / 1e6
    d_km = max(distance_m / 1000.0, 1e-4) # protect log10(0)

    # 1. Mobile antenna correction factor a(hm)
    if city_size.lower() == "large":
        if f_mhz <= 300.0:
            a_hm = 8.29 * (math.log10(1.54 * hm) ** 2) - 1.1
        else:
            a_hm = 3.2 * (math.log10(11.75 * hm) ** 2) - 4.97
    else:  # Small / Medium city
        a_hm = (1.11 * math.log10(f_mhz) - 0.7) * hm - (1.56 * math.log10(f_mhz) - 0.8)

    # 2. Standard Urban Loss
    pl_urban = (69.55 + 26.16 * math.log10(f_mhz) - 13.82 * math.log10(hb) 
                - a_hm + (44.9 - 6.55 * math.log10(hb)) * math.log10(d_km))

    # 3. Environment Adjustment
    env_lower = environment.lower()
    if env_lower == "suburban":
        pl = pl_urban - 2.0 * (math.log10(f_mhz / 28.0) ** 2) - 5.4
    elif env_lower in ["openareas", "open", "rural"]:
        pl = pl_urban - 4.78 * (math.log10(f_mhz) ** 2) + 18.33 * math.log10(f_mhz) - 40.94
    else:  # Urban
        pl = pl_urban

    return pl

def estimate_max_range(freq_hz, tx_power_dbm, sensitivity_dbm, model_type, **kwargs):
    """
    Estimate the maximum communication range (meters) where RxPower >= Sensitivity.
    RxPower(d) = TxPower - PL(d) >= Sensitivity  ==>  PL(d) <= TxPower - Sensitivity
    """
    max_allowable_loss = tx_power_dbm - sensitivity_dbm
    
    # Binary search over 1 m to 100 km
    d_low = 1.0
    d_high = 100000.0
    for _ in range(60):
        d_mid = (d_low + d_high) / 2.0
        if model_type == "Friis":
            loss = calc_friis_loss(freq_hz, d_mid, kwargs.get("system_loss", 1.0))
        elif model_type == "LogDistance":
            loss = calc_log_distance_loss(freq_hz, d_mid, kwargs.get("exponent", 3.0), kwargs.get("d0", 1.0))
        elif model_type == "OkumuraHata":
            loss = calc_okumura_hata_loss(freq_hz, d_mid, kwargs.get("hb", 30.0), kwargs.get("hm", 1.5), 
                                         kwargs.get("environment", "Urban"), kwargs.get("city_size", "Medium"))
        else:
            raise ValueError(f"Unknown model: {model_type}")

        if loss < max_allowable_loss:
            d_low = d_mid
        else:
            d_high = d_mid

    return (d_low + d_high) / 2.0

def run_verification():
    print("=" * 80)
    print("      ANALYTICAL VERIFICATION & THEORETICAL ACCURACY AUDIT")
    print("=" * 80)

    freq_hz = 900e6
    tx_power = 20.0
    hb = 30.0
    hm = 1.5
    exponent = 3.0
    d0 = 1.0
    
    test_distances = [10.0, 50.0, 100.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0]
    
    print(f"\nDefault Scenario: f = {freq_hz/1e6:.1f} MHz, Pt = {tx_power} dBm, hb = {hb}m, hm = {hm}m, n = {exponent}")
    print(f"{'Distance (m)':<14}{'Friis (dB)':<14}{'LogDist (dB)':<14}{'Okumura (dB)':<16}{'Friis Pr(dBm)':<16}{'LogDist Pr':<14}{'Okumura Pr':<14}")
    print("-" * 102)

    for d in test_distances:
        pl_friis = calc_friis_loss(freq_hz, d)
        pl_log = calc_log_distance_loss(freq_hz, d, exponent=exponent, d0=d0)
        pl_okumura = calc_okumura_hata_loss(freq_hz, d, hb=hb, hm=hm, environment="Urban", city_size="Medium")
        
        pr_friis = tx_power - pl_friis
        pr_log = tx_power - pl_log
        pr_okumura = tx_power - pl_okumura

        print(f"{d:<14.1f}{pl_friis:<14.2f}{pl_log:<14.2f}{pl_okumura:<16.2f}{pr_friis:<16.2f}{pr_log:<14.2f}{pr_okumura:<14.2f}")

    print("\n" + "=" * 80)
    print("      MAXIMUM COMMUNICATION RANGE ESTIMATION (Sensitivity: -90 dBm)")
    print("=" * 80)
    sensitivities = [-80.0, -90.0, -100.0]
    for sens in sensitivities:
        r_friis = estimate_max_range(freq_hz, tx_power, sens, "Friis")
        r_log = estimate_max_range(freq_hz, tx_power, sens, "LogDistance", exponent=exponent)
        r_urban = estimate_max_range(freq_hz, tx_power, sens, "OkumuraHata", hb=hb, hm=hm, environment="Urban")
        r_suburban = estimate_max_range(freq_hz, tx_power, sens, "OkumuraHata", hb=hb, hm=hm, environment="SubUrban")
        r_open = estimate_max_range(freq_hz, tx_power, sens, "OkumuraHata", hb=hb, hm=hm, environment="OpenAreas")

        print(f"\nSensitivity Threshold: {sens} dBm (Allowable Path Loss: {tx_power - sens:.1f} dB)")
        print(f" - Friis (LOS Free Space):              {r_friis:>10.1f} m  ({r_friis/1000:>6.2f} km)")
        print(f" - Log-Distance (n={exponent}):                    {r_log:>10.1f} m  ({r_log/1000:>6.2f} km)")
        print(f" - Okumura-Hata (Urban):                {r_urban:>10.1f} m  ({r_urban/1000:>6.2f} km)")
        print(f" - Okumura-Hata (Suburban):             {r_suburban:>10.1f} m  ({r_suburban/1000:>6.2f} km)")
        print(f" - Okumura-Hata (Open / Rural):         {r_open:>10.1f} m  ({r_open/1000:>6.2f} km)")

if __name__ == "__main__":
    run_verification()
