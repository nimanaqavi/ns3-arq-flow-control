# ARQ Flow Control Protocols in NS-3

## Project Description

This repository contains a network simulation project. The project uses the NS-3 simulator. The project implements three ARQ (Automatic Repeat reQuest) protocols. These protocols work at the Data Link Layer. The protocols control the flow of data over a lossy link.

The project also measures the performance of each protocol. The project changes three network parameters. These parameters are the Bit Error Rate, the propagation delay, and the window size. A Python script automates the tests. The script also creates comparison plots.

## Implemented Protocols

### 1. Stop-and-Wait (SAW)

Stop-and-Wait sends one frame at a time. The sender waits for an ACK before it sends the next frame. If the ACK does not arrive in time, the sender retransmits the frame. This protocol is simple. This protocol has low throughput on long links.

### 2. Go-Back-N (GBN)

Go-Back-N uses a sliding window. The sender can send several frames before it receives an ACK. The receiver sends cumulative ACKs. A cumulative ACK confirms all frames up to a given sequence number. If a frame is lost, the sender resends that frame and all later frames in the window.

### 3. Selective Repeat (SR)

Selective Repeat also uses a sliding window. The receiver sends an individual ACK for each frame. The sender tracks the ACK status of each frame separately. If a frame is lost, the sender resends only that frame. The sender does not resend correct frames.

## Repository Structure

```
├── src/
│   ├── saw_control.cc      # Stop-and-Wait NS-3 simulation
│   ├── gbn_control.cc      # Go-Back-N NS-3 simulation
│   └── sr_control.cc       # Selective Repeat NS-3 simulation
├── scripts/
│   └── sweep_runner.py     # Automation script for parameter sweeps and plots
├── report/
│   └── report.pdf          # Full analysis report
├── plots/                  # Generated comparison plots (output folder)
└── README.md
```

## Simulation Parameters and Metrics

### Network Topology

The simulation uses a Point-to-Point link. The link has a data rate of 1 Mbps. The link uses an error rate model. This model drops bits at a set rate.

### Swept Parameters

| Parameter | Range |
|---|---|
| Bit Error Rate (BER) | 10⁻⁶ to 10⁻³·⁵ |
| Propagation Delay | 0 ms to 100 ms |
| Window Size | 2, 4, 8, 16, 32, 64, 128 packets |

Note: Stop-and-Wait has a fixed window size of one packet. The window size sweep does not change the Stop-and-Wait result.

### Measured Metrics

* **Throughput (bps):** The rate of successful data delivery.
* **Average End-to-End Delay (ms):** The average time from packet creation to successful delivery.
* **Link Utilization (%):** The percentage of the link capacity used for successful data delivery.
* **Total Retransmissions:** The total count of retransmission events.

## Key Comparative Findings

### High Bit Error Rate

Selective Repeat gives the best throughput at high BER. Selective Repeat resends only damaged frames. This method saves bandwidth. Go-Back-N gives the worst throughput at high BER. Go-Back-N resends the full window after one lost frame. This method wastes bandwidth. Stop-and-Wait shows a slow and steady decline. Stop-and-Wait sends one frame at a time. A single error affects only one frame.

### High Propagation Delay

Stop-and-Wait shows the sharpest throughput drop as delay increases. The sender stays idle for the full round-trip time on every frame. Go-Back-N and Selective Repeat keep the link busier at high delay. Both protocols use a window to send several frames per round trip. At very high delay, the fixed window size no longer matches the bandwidth-delay product. Throughput drops for all three protocols at very high delay.

### Large Window Size

Selective Repeat throughput rises steadily as the window size grows. Selective Repeat handles a larger window well. Go-Back-N throughput rises at first. Go-Back-N throughput then falls after a certain window size. A large window in Go-Back-N increases the retransmission cost after an error. Stop-and-Wait throughput does not change with window size, because Stop-and-Wait always uses a window of one packet.

### Overall Ranking

Selective Repeat gives the best result in most test cases. Go-Back-N performs well only under low error rates and a tuned window size. Stop-and-Wait gives the weakest result in all test cases. Stop-and-Wait fits only simple links with very low error rates and short delays.

## How to Run

1. Copy the C++ files from `src/` to the NS-3 `scratch/` folder.

2. Run a single simulation with a command in this format:
```
./ns3 run "scratch/<protocol_name> --ber=<value> --delay=<value> --windowSize=<value>"
```
Example:
```
./ns3 run "scratch/sr_control --ber=0.00001 --delay=25ms --windowSize=32"
```

3. Run the automated Python sweep script to execute all test cases and generate the 2x2 comparison plots:
```
python3 scripts/sweep_runner.py
```
The script saves the plots in the `plots/` directory.
