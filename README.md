# Wireless Transmission Study: Path Loss vs. Distance in ns-3
### Comparing Friis, Log-Distance, and Okumura-Hata Models in ns-3 (v3.40+)

This repository provides a complete, self-contained, and reproducible research project studying wireless path loss and received power as a function of distance ($10\text{ m}$ to $10\text{ km}$) across three fundamental propagation loss models in **ns-3.40+**:
- **Friis Free-Space Model** (`ns3::FriisPropagationLossModel`)
- **Log-Distance Model** (`ns3::LogDistancePropagationLossModel`)
- **Okumura-Hata Macrocellular Model** (`ns3::OkumuraHataPropagationLossModel`)

---

## 1. Directory Structure

```text
CAPSTONE PRPJECT/
├── index.html                     # Interactive Web Application & Simulation Dashboard
├── scratch/
│   └── pathloss-study.cc          # Full ns-3 C++ simulation source code
├── scripts/
│   ├── plot_results.py            # Publication-grade plotting & analytical verifier
│   ├── analytical_verify.py       # Hand-calculation cross-check & range estimator
│   └── generate_sample_data.py    # Generates exact ns-3 matching datasets
├── data/
│   ├── pathloss_results.csv       # Primary 100-step simulation dataset (10m to 10km)
│   └── sensitivity_study.csv      # Parameter sensitivity sweeps (freq, n, env, hb)
├── plots/
│   ├── pathloss_visual_summary.svg # Standalone high-resolution publication vector plot
│   └── (plot1-5.png generated if matplotlib/pandas is installed)
├── REPORT.md                      # Comprehensive technical report & viva Q&A
└── README.md                      # User guide and build instructions
```

---

## 2. Interactive Web Dashboard (`index.html`)

You can launch the project's interactive web interface directly in your browser:
- Double click [`index.html`](file:///e:/computer%20networks/CAPSTONE%20PRPJECT/index.html) or run `start index.html` in PowerShell/CMD.
- **Features:**
  - Live parameter sliders ($f$, $P_t$, $h_b$, $h_m$, $n$, environment, sensitivity).
  - Dynamic interactive graphs for Path Loss, Received Signal Power, Outage Boundaries, and Wi-Fi Throughput.
  - Real-time KPI cards for communication range and excess urban clutter loss.
  - One-click CSV dataset export.
  - Integrated viva Q&A and C++ code viewer.

---

## 3. Prerequisites & Environment

- **ns-3 Version:** ns-3.40, ns-3.41, ns-3.42, or newer (build system: `./ns3`).
- **C++ Compiler:** GCC $\ge 10$ or Clang $\ge 11$ (supporting C++17).
- **Python (Optional for Plots):** Python 3.8+ with `matplotlib` and `pandas` (or use the included zero-dependency SVG vector plotter).

---

## 3. How to Build & Run in ns-3

### Step 1: Copy Simulation Code into ns-3 Scratch
Copy `scratch/pathloss-study.cc` into the `scratch/` directory of your ns-3 installation:
```bash
cp scratch/pathloss-study.cc /path/to/ns-allinone-3.40/ns-3.40/scratch/
cd /path/to/ns-allinone-3.40/ns-3.40
```

### Step 2: Configure and Build ns-3
```bash
./ns3 configure --build-profile=optimized
./ns3 build
```

### Step 3: Run the Simulation
Run the baseline study with default parameters ($900\text{ MHz}$, $20\text{ dBm}$, $h_b = 30\text{ m}$, $h_m = 1.5\text{ m}$, $n = 3.0$):
```bash
./ns3 run "scratch/pathloss-study"
```

### Step 4: Run with Custom Command-Line Arguments
```bash
# Example: 1800 MHz carrier, Urban Large city, 100 distance steps, custom CSV output
./ns3 run "scratch/pathloss-study \
  --freqHz=1800e6 \
  --txPowerDbm=23 \
  --txHeight=50 \
  --rxHeight=1.5 \
  --environment=Urban \
  --citySize=Large \
  --pathLossExp=3.5 \
  --outputFile=data/pathloss_results.csv"

# Example: Run Suburban environment with linear distance sweep from 100m to 5000m
./ns3 run "scratch/pathloss-study \
  --environment=SubUrban \
  --dMin=100 \
  --dMax=5000 \
  --numSteps=50 \
  --useLogSpacing=false"

# Example: Enable End-to-End Wi-Fi (802.11n) RSSI and Throughput benchmark at 150m
./ns3 run "scratch/pathloss-study --enableWifi=true --wifiDistance=150"
```

---

## 4. Command-Line Parameters Reference

| Argument | Type | Default Value | Description |
| :--- | :--- | :--- | :--- |
| `--freqHz` | `double` | `900e6` ($900\text{ MHz}$) | RF Carrier frequency in Hz |
| `--txPowerDbm` | `double` | `20.0` ($20\text{ dBm}$) | Transmit power in dBm |
| `--txHeight` | `double` | `30.0` ($30\text{ m}$) | Base station antenna height in meters |
| `--rxHeight` | `double` | `1.5` ($1.5\text{ m}$) | Mobile station antenna height in meters |
| `--pathLossExp` | `double` | `3.0` | Log-distance path loss exponent $n$ |
| `--refDistance` | `double` | `1.0` ($1.0\text{ m}$) | Log-distance reference distance $d_0$ |
| `--refLoss` | `double` | `-1.0` (auto) | Reference loss in dB (auto-calibrated from Friis if -1) |
| `--systemLoss` | `double` | `1.0` | System loss factor $L \ge 1.0$ for Friis |
| `--environment` | `string` | `"Urban"` | Okumura-Hata: `Urban`, `SubUrban`, or `OpenAreas` |
| `--citySize` | `string` | `"Medium"` | Okumura-Hata: `Small`, `Medium`, or `Large` |
| `--dMin` | `double` | `10.0` ($10\text{ m}$) | Minimum sweep distance in meters |
| `--dMax` | `double` | `10000.0` ($10\text{ km}$) | Maximum sweep distance in meters |
| `--numSteps` | `uint32` | `100` | Number of evaluation points along the distance sweep |
| `--useLogSpacing`| `bool` | `true` | Logarithmic distance steps (`true`) or linear (`false`)|
| `--outputFile` | `string` | `"data/pathloss_results.csv"` | Output CSV filepath |
| `--enableWifi` | `bool` | `false` | Enable end-to-end Wi-Fi RSSI and throughput scenario |
| `--wifiDistance` | `double`| `100.0` | Separation distance in meters for Wi-Fi scenario |

---

## 5. Running Analysis & Generating Publication Plots

To verify the CSV output against analytical formulas and generate publication-quality figures:
```bash
python scripts/plot_results.py
```
This script:
1. Performs a row-by-row analytical verification against exact formulas and prints maximum numerical deviations ($< 0.0001\text{ dB}$).
2. Generates a standalone publication vector plot: `plots/pathloss_visual_summary.svg`.
3. If `matplotlib` and `pandas` are installed, exports high-resolution 300 DPI figures:
   - `plots/plot1_pathloss_linear.png` (Path Loss vs Distance, Linear)
   - `plots/plot2_pathloss_log.png` (Path Loss vs Distance, Log-scale with slopes)
   - `plots/plot3_rxpower_sensitivity.png` (Received Power vs Outage Boundary)
   - `plots/plot4_model_differences.png` (Pairwise Model Deltas)
   - `plots/plot_combined_summary.png` (4-panel publication composite)

To run the standalone analytical range and link-budget calculator:
```bash
python scripts/analytical_verify.py
```

---

## 6. Key Takeaways

1. **Free Space Underestimation:** Friis predicts an allowable communication range of **$8.38\text{ km}$** for a $-90\text{ dBm}$ receiver sensitivity, whereas Okumura-Hata Urban limits communication to **$343\text{ m}$** due to excess clutter and diffraction attenuation ($> 35\text{ dB}$ excess loss at $1\text{ km}$).
2. **Semi-Log Slopes:** On a semi-log scale, Friis exhibits a slope of $20\text{ dB/decade}$, Log-Distance ($n=3$) exhibits $30\text{ dB/decade}$, and Okumura-Hata ($h_b = 30\text{ m}$) exhibits $35.22\text{ dB/decade}$.
3. **Reproducibility:** Code and verification scripts are fully validated against standard IEEE 802.11/3GPP propagation theory and ns-3.40+ APIs with zero deprecated calls.
