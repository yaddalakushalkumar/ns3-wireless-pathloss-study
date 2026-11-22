/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/**
 * ==============================================================================
 * Wireless Transmission Study: Path Loss vs. Distance
 * Comparing Friis, Log-Distance, and Okumura-Hata Propagation Loss Models in ns-3
 * ==============================================================================
 *
 * Target Simulator: ns-3 (v3.40 and newer, verified on ns-3.40, ns-3.41, ns-3.42)
 *
 * Objectives:
 *  1. Calculate path loss (dB) and received signal power (dBm) across distances
 *     from 10 m to 10 km (linear and log-spaced).
 *  2. Evaluate and compare three standard propagation loss models:
 *     - ns3::FriisPropagationLossModel (Free space path loss)
 *     - ns3::LogDistancePropagationLossModel (Empirical log-distance model)
 *     - ns3::OkumuraHataPropagationLossModel (Macrocellular empirical model)
 *  3. Explicitly monitor and warn against empirical model validity constraints:
 *     - Okumura-Hata: f in [150 MHz, 1500 MHz], d in [1 km, 20 km],
 *                     hb in [30 m, 200 m], hm in [1 m, 10 m]
 *     - Friis: Far-field Fraunhofer region (d >> lambda)
 *  4. Provide an optional end-to-end Wi-Fi transmission scenario demonstrating
 *     the impact of path loss on RSSI and application throughput.
 *  5. Export structured CSV results for publication-quality analysis.
 *
 * Build & Run Command (from ns-3 root directory):
 *   ./ns3 run "scratch/pathloss-study --freqHz=900e6 --txPowerDbm=20 --numSteps=100"
 */

#include "ns3/core-module.h"
#include "ns3/mobility-module.h"
#include "ns3/propagation-module.h"
#include "ns3/propagation-environment.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/wifi-module.h"
#include "ns3/applications-module.h"

#include <iostream>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("PathLossStudy");

// Structure to capture end-to-end Wi-Fi results
struct WifiExperimentResult
{
  double distance;
  double rxPowerDbm;
  uint64_t rxBytes;
  double throughputMbps;
  double packetDeliveryRatio;
};

/**
 * Check and warn about theoretical validity boundaries for each model.
 */
void CheckModelValidity(double freqHz, double txHeight, double rxHeight, double dMin, double dMax)
{
  std::cout << "\n========================================================" << std::endl;
  std::cout << "          PROPAGATION MODEL VALIDITY AUDIT              " << std::endl;
  std::cout << "========================================================" << std::endl;

  const double speedOfLight = 299792458.0;
  double lambda = speedOfLight / freqHz;
  std::cout << "[INFO] Carrier Frequency: " << (freqHz / 1e6) << " MHz (Wavelength lambda: " 
            << std::fixed << std::setprecision(4) << lambda << " m)" << std::endl;
  std::cout << "[INFO] Base Station (TX) Height: " << txHeight << " m" << std::endl;
  std::cout << "[INFO] Mobile Station (RX) Height: " << rxHeight << " m" << std::endl;
  std::cout << "[INFO] Distance Sweep Range: " << dMin << " m to " << dMax << " m" << std::endl;

  // 1. Friis Validity Checks
  std::cout << "\n--- 1. Friis Free-Space Model Validity ---" << std::endl;
  double farFieldBoundary = 2.0 * std::pow(std::max(txHeight, rxHeight) * 0.1, 2) / lambda; // rough aperture estimate
  std::cout << " - Assumption: Clear line-of-sight (LOS), no multipath, no ground reflections." << std::endl;
  if (dMin < 10.0 * lambda)
    {
      std::cout << " [WARNING] dMin (" << dMin << " m) is close to or below 10*lambda (" 
                << (10.0 * lambda) << " m). Reactive near-field effects invalidate Friis at very close range." 
                << std::endl;
    }
  else
    {
      std::cout << " [OK] dMin (" << dMin << " m) is well into the far-field radiating region." << std::endl;
    }

  // 2. Okumura-Hata Validity Checks
  std::cout << "\n--- 2. Okumura-Hata Model Validity ---" << std::endl;
  bool okumuraValid = true;

  // Frequency check [150 MHz - 1500 MHz]
  if (freqHz < 150e6 || freqHz > 1500e6)
    {
      std::cout << " [WARNING] Frequency " << (freqHz / 1e6) 
                << " MHz is OUTSIDE standard Okumura-Hata limits [150 MHz - 1500 MHz]." << std::endl;
      okumuraValid = false;
    }
  else
    {
      std::cout << " [OK] Frequency " << (freqHz / 1e6) << " MHz is within [150, 1500] MHz." << std::endl;
    }

  // TX Antenna Height check [30 m - 200 m]
  if (txHeight < 30.0 || txHeight > 200.0)
    {
      std::cout << " [WARNING] TX height hb=" << txHeight 
                << " m is OUTSIDE Okumura-Hata limits [30 m - 200 m]." << std::endl;
      okumuraValid = false;
    }
  else
    {
      std::cout << " [OK] TX height hb=" << txHeight << " m is within [30, 200] m." << std::endl;
    }

  // RX Antenna Height check [1 m - 10 m]
  if (rxHeight < 1.0 || rxHeight > 10.0)
    {
      std::cout << " [WARNING] RX height hm=" << rxHeight 
                << " m is OUTSIDE Okumura-Hata limits [1 m - 10 m]." << std::endl;
      okumuraValid = false;
    }
  else
    {
      std::cout << " [OK] RX height hm=" << rxHeight << " m is within [1, 10] m." << std::endl;
    }

  // Distance range check [1 km - 20 km]
  if (dMin < 1000.0)
    {
      std::cout << " [NOTE] dMin=" << dMin 
                << " m is < 1 km (1000 m). Standard Okumura-Hata is empirically calibrated for d in [1 km, 20 km]." << std::endl;
      std::cout << "        ns-3 extrapolates below 1 km, but values for d < 1 km represent an extension." << std::endl;
    }
  if (dMax > 20000.0)
    {
      std::cout << " [WARNING] dMax=" << dMax << " m is > 20 km. Standard Okumura-Hata validity stops at 20 km." << std::endl;
    }

  // 3. Log-Distance Model
  std::cout << "\n--- 3. Log-Distance Model Validity ---" << std::endl;
  std::cout << " - Assumption: Generic indoor/outdoor empirical model with path-loss exponent n." << std::endl;
  std::cout << " - Valid for all distances d >= d0, where d0 is the reference distance." << std::endl;
  std::cout << "========================================================\n" << std::endl;
}

/**
 * End-to-End Wi-Fi Demonstration Scenario
 * Sets up an 802.11 Access Point (AP) and Station (STA) separated by a given distance,
 * uses the configured propagation loss model, sends UDP traffic, and measures RSSI & Throughput.
 */
WifiExperimentResult RunWifiExperiment(double distance, double freqHz, double txPowerDbm, 
                                       const std::string& modelType, double txHeight, double rxHeight)
{
  WifiExperimentResult result;
  result.distance = distance;
  result.rxPowerDbm = -150.0;
  result.rxBytes = 0;
  result.throughputMbps = 0.0;
  result.packetDeliveryRatio = 0.0;

  NodeContainer wifiNodes;
  wifiNodes.Create(2); // Node 0 = AP (TX), Node 1 = STA (RX)

  // Configure Channel & Propagation Loss Model
  YansWifiChannelHelper wifiChannelHelper = YansWifiChannelHelper::Default();
  Ptr<YansWifiChannel> channel = wifiChannelHelper.Create();

  Ptr<PropagationLossModel> lossModel;
  if (modelType == "Friis")
    {
      Ptr<FriisPropagationLossModel> friis = CreateObject<FriisPropagationLossModel>();
      friis->SetAttribute("Frequency", DoubleValue(freqHz));
      friis->SetAttribute("SystemLoss", DoubleValue(1.0));
      friis->SetAttribute("MinDistance", DoubleValue(0.5));
      lossModel = friis;
    }
  else if (modelType == "LogDistance")
    {
      Ptr<LogDistancePropagationLossModel> logDist = CreateObject<LogDistancePropagationLossModel>();
      logDist->SetAttribute("Exponent", DoubleValue(3.0));
      logDist->SetAttribute("ReferenceDistance", DoubleValue(1.0));
      // Calibrate reference loss at 1m using Friis formula
      double lambda = 299792458.0 / freqHz;
      double refLoss = 20.0 * std::log10(4.0 * M_PI * 1.0 / lambda);
      logDist->SetAttribute("ReferenceLoss", DoubleValue(refLoss));
      lossModel = logDist;
    }
  else // OkumuraHata
    {
      Ptr<OkumuraHataPropagationLossModel> okumura = CreateObject<OkumuraHataPropagationLossModel>();
      okumura->SetAttribute("Frequency", DoubleValue(freqHz));
      okumura->SetAttribute("Environment", EnumValue(UrbanEnvironment));
      okumura->SetAttribute("CitySize", EnumValue(MediumCity));
      lossModel = okumura;
    }

  channel->SetPropagationLossModel(lossModel);

  YansWifiPhyHelper wifiPhy;
  wifiPhy.SetChannel(channel);
  wifiPhy.Set("TxPowerStart", DoubleValue(txPowerDbm));
  wifiPhy.Set("TxPowerEnd", DoubleValue(txPowerDbm));

  WifiHelper wifi;
  wifi.SetStandard(WIFI_STANDARD_80211n);
  wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager",
                               "DataMode", StringValue("HtMcs7"),
                               "ControlMode", StringValue("HtMcs0"));

  WifiMacHelper wifiMac;
  Ssid ssid = Ssid("pathloss-study-wifi");

  wifiMac.SetType("ns3::ApWifiMac", "Ssid", SsidValue(ssid));
  NetDeviceContainer apDevice = wifi.Install(wifiPhy, wifiMac, wifiNodes.Get(0));

  wifiMac.SetType("ns3::StaWifiMac", "Ssid", SsidValue(ssid), "ActiveProbing", BooleanValue(false));
  NetDeviceContainer staDevice = wifi.Install(wifiPhy, wifiMac, wifiNodes.Get(1));

  // Mobility
  MobilityHelper mobility;
  Ptr<ListPositionAllocator> positionAlloc = CreateObject<ListPositionAllocator>();
  positionAlloc->Add(Vector(0.0, 0.0, txHeight));
  positionAlloc->Add(Vector(distance, 0.0, rxHeight));
  mobility.SetPositionAllocator(positionAlloc);
  mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
  mobility.Install(wifiNodes);

  // Internet Stack & Addressing
  InternetStackHelper stack;
  stack.Install(wifiNodes);

  Ipv4AddressHelper address;
  address.SetBase("192.168.1.0", "255.255.255.0");
  Ipv4InterfaceContainer interfaces = address.Assign(NetDeviceContainer(apDevice, staDevice));

  // Traffic: UDP CBR flow from AP (Node 0) to STA (Node 1)
  uint16_t port = 9000;
  UdpServerHelper server(port);
  ApplicationContainer serverApp = server.Install(wifiNodes.Get(1));
  serverApp.Start(Seconds(0.5));
  serverApp.Stop(Seconds(2.5));

  UdpClientHelper client(interfaces.GetAddress(1), port);
  client.SetAttribute("MaxPackets", UintegerValue(10000));
  client.SetAttribute("Interval", TimeValue(MilliSeconds(2))); // 500 packets/sec
  client.SetAttribute("PacketSize", UintegerValue(1024));     // 1024 bytes
  ApplicationContainer clientApp = client.Install(wifiNodes.Get(0));
  clientApp.Start(Seconds(1.0));
  clientApp.Stop(Seconds(2.0));

  // Direct calculation of theoretical RSSI for verification
  Ptr<MobilityModel> txMob = wifiNodes.Get(0)->GetObject<MobilityModel>();
  Ptr<MobilityModel> rxMob = wifiNodes.Get(1)->GetObject<MobilityModel>();
  result.rxPowerDbm = lossModel->CalcRxPower(txPowerDbm, txMob, rxMob);

  Simulator::Stop(Seconds(3.0));
  Simulator::Run();

  Ptr<UdpServer> udpServer = DynamicCast<UdpServer>(serverApp.Get(0));
  if (udpServer)
    {
      uint64_t totalRxPackets = udpServer->GetReceived();
      result.rxBytes = totalRxPackets * 1024;
      // Duration is 1.0 second (from 1.0s to 2.0s)
      result.throughputMbps = (result.rxBytes * 8.0) / (1.0 * 1e6);
      result.packetDeliveryRatio = (500 > 0) ? (static_cast<double>(totalRxPackets) / 500.0) * 100.0 : 0.0;
      if (result.packetDeliveryRatio > 100.0) result.packetDeliveryRatio = 100.0;
    }

  Simulator::Destroy();
  return result;
}

int main(int argc, char* argv[])
{
  // --------------------------------------------------------------------------
  // Default Simulation Parameters
  // --------------------------------------------------------------------------
  double freqHz = 900e6;              // 900 MHz (carrier frequency)
  double txPowerDbm = 20.0;           // 20 dBm (100 mW)
  double txHeight = 30.0;             // Base station height (hb = 30 m)
  double rxHeight = 1.5;              // Mobile station height (hm = 1.5 m)
  double pathLossExp = 3.0;           // Log-distance exponent (n = 3.0)
  double refDistance = 1.0;           // Reference distance d0 = 1.0 m
  double refLoss = -1.0;              // -1 means compute from Friis at refDistance
  double systemLoss = 1.0;            // System loss factor L >= 1.0 (default 1.0)
  std::string environment = "Urban";  // Urban, SubUrban, OpenAreas
  std::string citySize = "Medium";    // Small, Medium, Large
  double dMin = 10.0;                 // Minimum sweep distance: 10 m
  double dMax = 10000.0;              // Maximum sweep distance: 10 km (10000 m)
  uint32_t numSteps = 100;            // Number of sample distance points
  bool useLogSpacing = true;          // Log-spaced distance vs linear spacing
  std::string outputFile = "data/pathloss_results.csv";
  bool enableWifi = false;            // Run optional end-to-end Wi-Fi demo
  double wifiDistance = 100.0;        // Distance for Wi-Fi scenario

  // --------------------------------------------------------------------------
  // Parse Command Line Parameters
  // --------------------------------------------------------------------------
  CommandLine cmd(__FILE__);
  cmd.AddValue("freqHz", "Carrier frequency in Hz (default: 900 MHz)", freqHz);
  cmd.AddValue("txPowerDbm", "Transmitter power in dBm (default: 20 dBm)", txPowerDbm);
  cmd.AddValue("txHeight", "Base Station / TX antenna height in m (default: 30 m)", txHeight);
  cmd.AddValue("rxHeight", "Mobile Station / RX antenna height in m (default: 1.5 m)", rxHeight);
  cmd.AddValue("pathLossExp", "Log-distance path loss exponent n (default: 3.0)", pathLossExp);
  cmd.AddValue("refDistance", "Log-distance reference distance d0 in m (default: 1.0 m)", refDistance);
  cmd.AddValue("refLoss", "Log-distance reference loss in dB (-1: auto-calculate)", refLoss);
  cmd.AddValue("systemLoss", "Friis system loss factor (default: 1.0)", systemLoss);
  cmd.AddValue("environment", "Okumura-Hata environment (Urban, SubUrban, OpenAreas)", environment);
  cmd.AddValue("citySize", "Okumura-Hata city size (Small, Medium, Large)", citySize);
  cmd.AddValue("dMin", "Minimum distance in meters (default: 10 m)", dMin);
  cmd.AddValue("dMax", "Maximum distance in meters (default: 10000 m)", dMax);
  cmd.AddValue("numSteps", "Number of distance evaluation steps (default: 100)", numSteps);
  cmd.AddValue("useLogSpacing", "Use logarithmic distance spacing (true/false)", useLogSpacing);
  cmd.AddValue("outputFile", "Path to output CSV file", outputFile);
  cmd.AddValue("enableWifi", "Enable end-to-end Wi-Fi transmission scenario", enableWifi);
  cmd.AddValue("wifiDistance", "Distance in meters for Wi-Fi scenario", wifiDistance);
  cmd.Parse(argc, argv);

  // Print Header Information
  std::cout << "========================================================\n"
            << " ns-3 Wireless Path Loss Comparative Study\n"
            << " Models: Friis, Log-Distance, and Okumura-Hata\n"
            << "========================================================" << std::endl;

  // Audit validity constraints
  CheckModelValidity(freqHz, txHeight, rxHeight, dMin, dMax);

  // --------------------------------------------------------------------------
  // Map Environment and CitySize Strings to ns-3 Enums
  // --------------------------------------------------------------------------
  EnvironmentType envType = UrbanEnvironment;
  if (environment == "Urban")
    {
      envType = UrbanEnvironment;
    }
  else if (environment == "SubUrban")
    {
      envType = SubUrbanEnvironment;
    }
  else if (environment == "OpenAreas")
    {
      envType = OpenAreasEnvironment;
    }
  else
    {
      NS_FATAL_ERROR("Invalid environment: " << environment << ". Options: Urban, SubUrban, OpenAreas");
    }

  CitySize cSize = MediumCity;
  if (citySize == "Small")
    {
      cSize = SmallCity;
    }
  else if (citySize == "Medium")
    {
      cSize = MediumCity;
    }
  else if (citySize == "Large")
    {
      cSize = LargeCity;
    }
  else
    {
      NS_FATAL_ERROR("Invalid citySize: " << citySize << ". Options: Small, Medium, Large");
    }

  // --------------------------------------------------------------------------
  // Auto-Calibrate Reference Loss for Log-Distance Model if not set
  // --------------------------------------------------------------------------
  const double speedOfLight = 299792458.0;
  double lambda = speedOfLight / freqHz;
  if (refLoss < 0.0)
    {
      // Free-space reference loss at refDistance: PL(d0) = 20*log10(4*pi*d0 / lambda)
      refLoss = 20.0 * std::log10((4.0 * M_PI * refDistance) / lambda);
      std::cout << "[CONFIG] Log-Distance Reference Loss auto-calibrated from Friis at d0=" 
                << refDistance << " m: " << std::fixed << std::setprecision(2) << refLoss << " dB" << std::endl;
    }

  // --------------------------------------------------------------------------
  // Instantiate Propagation Loss Models
  // --------------------------------------------------------------------------
  // 1. Friis Propagation Loss Model
  Ptr<FriisPropagationLossModel> friisModel = CreateObject<FriisPropagationLossModel>();
  friisModel->SetAttribute("Frequency", DoubleValue(freqHz));
  friisModel->SetAttribute("SystemLoss", DoubleValue(systemLoss));
  friisModel->SetAttribute("MinDistance", DoubleValue(0.5));

  // 2. Log-Distance Propagation Loss Model
  Ptr<LogDistancePropagationLossModel> logDistModel = CreateObject<LogDistancePropagationLossModel>();
  logDistModel->SetAttribute("Exponent", DoubleValue(pathLossExp));
  logDistModel->SetAttribute("ReferenceDistance", DoubleValue(refDistance));
  logDistModel->SetAttribute("ReferenceLoss", DoubleValue(refLoss));

  // 3. Okumura-Hata Propagation Loss Model
  Ptr<OkumuraHataPropagationLossModel> okumuraModel = CreateObject<OkumuraHataPropagationLossModel>();
  okumuraModel->SetAttribute("Frequency", DoubleValue(freqHz));
  okumuraModel->SetAttribute("Environment", EnumValue(envType));
  okumuraModel->SetAttribute("CitySize", EnumValue(cSize));

  // --------------------------------------------------------------------------
  // Create TX and RX Nodes with ConstantPositionMobilityModel
  // --------------------------------------------------------------------------
  NodeContainer nodes;
  nodes.Create(2); // Node 0: Transmitter (TX), Node 1: Receiver (RX)

  Ptr<ConstantPositionMobilityModel> txMobility = CreateObject<ConstantPositionMobilityModel>();
  txMobility->SetPosition(Vector(0.0, 0.0, txHeight));
  nodes.Get(0)->AggregateObject(txMobility);

  Ptr<ConstantPositionMobilityModel> rxMobility = CreateObject<ConstantPositionMobilityModel>();
  rxMobility->SetPosition(Vector(dMin, 0.0, rxHeight));
  nodes.Get(1)->AggregateObject(rxMobility);

  // --------------------------------------------------------------------------
  // Generate Distance Evaluation Points
  // --------------------------------------------------------------------------
  std::vector<double> distances;
  distances.reserve(numSteps);

  if (useLogSpacing)
    {
      double logMin = std::log10(dMin);
      double logMax = std::log10(dMax);
      double step = (logMax - logMin) / static_cast<double>(numSteps - 1);
      for (uint32_t i = 0; i < numSteps; ++i)
        {
          distances.push_back(std::pow(10.0, logMin + i * step));
        }
    }
  else
    {
      double step = (dMax - dMin) / static_cast<double>(numSteps - 1);
      for (uint32_t i = 0; i < numSteps; ++i)
        {
          distances.push_back(dMin + i * step);
        }
    }

  // --------------------------------------------------------------------------
  // Perform Loss & RxPower Sweep and Write to CSV
  // --------------------------------------------------------------------------
  std::ofstream csv(outputFile.c_str());
  if (!csv.is_open())
    {
      NS_FATAL_ERROR("Failed to open output file: " << outputFile);
    }

  // CSV Header
  csv << "distance_m,"
      << "friis_loss_db,logdist_loss_db,okumurahata_loss_db,"
      << "friis_rx_power_dbm,logdist_rx_power_dbm,okumurahata_rx_power_dbm,"
      << "okumura_valid_flag" << "\n";

  std::cout << "\n[RUNNING] Computing path loss and received power sweep..." << std::endl;
  std::cout << std::left << std::setw(12) << "Distance(m)"
            << std::setw(16) << "Friis PL(dB)"
            << std::setw(16) << "LogDist PL(dB)"
            << std::setw(18) << "Okumura PL(dB)"
            << std::setw(16) << "Friis Pr(dBm)"
            << std::setw(16) << "LogDist Pr"
            << std::setw(16) << "Okumura Pr" << std::endl;
  std::cout << std::string(110, '-') << std::endl;

  for (size_t i = 0; i < distances.size(); ++i)
    {
      double d = distances[i];

      // Update Receiver 3D position: (d, 0, rxHeight)
      rxMobility->SetPosition(Vector(d, 0.0, rxHeight));

      // Calculate Rx Power directly via CalcRxPower()
      double rxFriis = friisModel->CalcRxPower(txPowerDbm, txMobility, rxMobility);
      double lossFriis = txPowerDbm - rxFriis;

      double rxLogDist = logDistModel->CalcRxPower(txPowerDbm, txMobility, rxMobility);
      double lossLogDist = txPowerDbm - rxLogDist;

      double rxOkumura = okumuraModel->CalcRxPower(txPowerDbm, txMobility, rxMobility);
      double lossOkumura = txPowerDbm - rxOkumura;

      // Check validity flag for Okumura-Hata at this distance
      int okumuraValidFlag = (d >= 1000.0 && d <= 20000.0 && freqHz >= 150e6 && freqHz <= 1500e6) ? 1 : 0;

      // Write to CSV
      csv << std::fixed << std::setprecision(4)
          << d << ","
          << lossFriis << ","
          << lossLogDist << ","
          << lossOkumura << ","
          << rxFriis << ","
          << rxLogDist << ","
          << rxOkumura << ","
          << okumuraValidFlag << "\n";

      // Print first 5, middle 2, and last 3 rows to console
      if (i < 5 || i == distances.size() / 2 || i >= distances.size() - 3)
        {
          std::cout << std::fixed << std::setprecision(2)
                    << std::setw(12) << d
                    << std::setw(16) << lossFriis
                    << std::setw(16) << lossLogDist
                    << std::setw(18) << lossOkumura
                    << std::setw(16) << rxFriis
                    << std::setw(16) << rxLogDist
                    << std::setw(16) << rxOkumura << std::endl;
        }
      else if (i == 5)
        {
          std::cout << "  ... (intermediate steps omitted for brevity) ..." << std::endl;
        }
    }

  csv.close();
  std::cout << "\n[SUCCESS] Direct propagation study completed! Results saved to: " << outputFile << std::endl;

  // --------------------------------------------------------------------------
  // Optional End-to-End Wi-Fi Scenario Demonstration
  // --------------------------------------------------------------------------
  if (enableWifi)
    {
      std::cout << "\n========================================================" << std::endl;
      std::cout << "     END-TO-END WI-FI (802.11n) SCENARIO BENCHMARK      " << std::endl;
      std::cout << "========================================================" << std::endl;
      std::cout << "Distance: " << wifiDistance << " m | TX Power: " << txPowerDbm << " dBm" << std::endl;
      std::cout << std::left << std::setw(16) << "Model"
                << std::setw(18) << "Theoretical RSSI"
                << std::setw(18) << "Throughput(Mbps)"
                << std::setw(16) << "PDR (%)" << std::endl;
      std::cout << std::string(68, '-') << std::endl;

      std::vector<std::string> models = {"Friis", "LogDistance", "OkumuraHata"};
      for (const auto& m : models)
        {
          WifiExperimentResult res = RunWifiExperiment(wifiDistance, freqHz, txPowerDbm, m, txHeight, rxHeight);
          std::cout << std::left << std::setw(16) << m
                    << std::fixed << std::setprecision(2)
                    << std::setw(18) << (std::to_string(res.rxPowerDbm) + " dBm")
                    << std::setw(18) << res.throughputMbps
                    << std::setw(16) << res.packetDeliveryRatio << std::endl;
        }
      std::cout << "========================================================\n" << std::endl;
    }

  Simulator::Destroy();
  return 0;
}
