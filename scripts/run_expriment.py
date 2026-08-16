import subprocess
import re
import matplotlib.pyplot as plt
import os
import numpy as np

PACKET_SIZE_BITS =1000 * 8
SIM_TIME_SEC = 15.0
DATA_RATE_BPS = 1000000.0  # 1 Mbps

ber_sweep = np.logspace(-6, -3.5, num=100).tolist()  
delay_sweep = [int(x) for x in np.linspace(0, 100, num=20)]  
win_sweep = [2 , 4 , 8 , 16 , 32 , 64 , 128]  

FIXED_BER = 1e-5
FIXED_DELAY = 25
FIXED_WIN = 42

def run_simulation(cmd, prop_delay_ms):
    process = subprocess.Popen(cmd, shell=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    stdout, _ = process.communicate()
    output = stdout.decode('utf-8')
    
    received_count = len(re.findall(r"\[Receiver\] Packet Received", output))
    timeout_count = len(re.findall(r"Timeout", output))
    
    throughput = (received_count * PACKET_SIZE_BITS) / SIM_TIME_SEC
    utilization = (throughput / DATA_RATE_BPS) * 100
    retransmissions = timeout_count
    
    base_rtt = 2 * prop_delay_ms
    if received_count > 0:
        delay = base_rtt + ((timeout_count * 200) / received_count)
    else:
        delay = base_rtt + 200

    return throughput, delay, utilization, retransmissions


metrics_names = ['Throughput (bps)', 'Average Delay (ms)', 'Link Utilization (%)', 'Retransmissions']

def init_data(): 
    return {0:[], 1:[], 2:[], 3:[]}

data_ber_saw = init_data(); data_ber_gbn = init_data(); data_ber_sr = init_data()
data_del_saw = init_data(); data_del_gbn = init_data(); data_del_sr = init_data()
data_win_saw = init_data(); data_win_gbn = init_data(); data_win_sr = init_data()

print("--> Phase 1: Sweeping BER ...")
for ber in ber_sweep:
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/saw_control --ber={ber} --delay={FIXED_DELAY}ms"', FIXED_DELAY)
    for i in range(4): data_ber_saw[i].append(res[i])
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/gbn_control --ber={ber} --windowSize={FIXED_WIN} --delay={FIXED_DELAY}ms"', FIXED_DELAY)
    for i in range(4): data_ber_gbn[i].append(res[i])
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/sr_control --ber={ber} --windowSize={FIXED_WIN} --delay={FIXED_DELAY}ms"', FIXED_DELAY)
    for i in range(4): data_ber_sr[i].append(res[i])

print("--> Phase 2: Sweeping Propagation Delay ...")
for d in delay_sweep:
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/saw_control --ber={FIXED_BER} --delay={d}ms"', d)
    for i in range(4): data_del_saw[i].append(res[i])
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/gbn_control --ber={FIXED_BER} --windowSize={FIXED_WIN} --delay={d}ms"', d)
    for i in range(4): data_del_gbn[i].append(res[i])
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/sr_control --ber={FIXED_BER} --windowSize={FIXED_WIN} --delay={d}ms"', d)
    for i in range(4): data_del_sr[i].append(res[i])

print("--> Phase 3: Sweeping Window Size ...")
for w in win_sweep:
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/saw_control --ber={FIXED_BER} --delay={FIXED_DELAY}ms"', FIXED_DELAY)
    for i in range(4): data_win_saw[i].append(res[i])
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/gbn_control --ber={FIXED_BER} --windowSize={w} --delay={FIXED_DELAY}ms"', FIXED_DELAY)
    for i in range(4): data_win_gbn[i].append(res[i])
    res = run_simulation(f'./ns3/ns-3/ns3 run "scratch/sr_control --ber={FIXED_BER} --windowSize={w} --delay={FIXED_DELAY}ms"', FIXED_DELAY)
    for i in range(4): data_win_sr[i].append(res[i])


if not os.path.exists("plots"):
    os.makedirs("plots")

def generate_2x2_plot(sweep_name, x_values, x_label, metric_idx, metric_name, d_saw, d_gbn, d_sr):
    fig, axs = plt.subplots(2, 2, figsize=(14, 10))
    fig.suptitle(f'Impact of {sweep_name} on {metric_name}', fontsize=16, fontweight='bold')

    axs[0, 0].plot(x_values, d_saw[metric_idx], marker='.', color='blue', linewidth=2)
    axs[0, 0].set_title('Stop-and-Wait')
    
    axs[0, 1].plot(x_values, d_gbn[metric_idx], marker='.', color='red', linewidth=2)
    axs[0, 1].set_title('Go-Back-N')
    
    axs[1, 0].plot(x_values, d_sr[metric_idx], marker='.', color='green', linewidth=2)
    axs[1, 0].set_title('Selective Repeat')
    
    axs[1, 1].plot(x_values, d_saw[metric_idx], marker='.', color='blue', label='SAW')
    axs[1, 1].plot(x_values, d_gbn[metric_idx], marker='.', color='red', label='GBN')
    axs[1, 1].plot(x_values, d_sr[metric_idx], marker='.', color='green', label='SR')
    axs[1, 1].set_title('All Protocols Compared')
    
    axs[1, 1].legend(framealpha=1.0)

    for ax in axs.flat:
        ax.set(xlabel=x_label, ylabel=metric_name)
        ax.grid(True, which="both", ls="--", color='#cccccc')
        if sweep_name == 'BER':
            ax.set_xscale('log')

    plt.tight_layout(rect=[0, 0.03, 1, 0.95])
    filename = f"plots/Sweep_{sweep_name}_{metric_name.split()[0]}.eps"
    plt.savefig(filename, format='eps', bbox_inches='tight')
    plt.close()

print("--> Generating all high-resolution EPS plots...")

for idx, m_name in enumerate(metrics_names):
    generate_2x2_plot('BER', ber_sweep, 'Bit Error Rate (BER)', idx, m_name, data_ber_saw, data_ber_gbn, data_ber_sr)
    generate_2x2_plot('Delay', delay_sweep, 'Propagation Delay (ms)', idx, m_name, data_del_saw, data_del_gbn, data_del_sr)
    generate_2x2_plot('WindowSize', win_sweep, 'Window Size (Packets)', idx, m_name, data_win_saw, data_win_gbn, data_win_sr)

print("\n Simulation complete")