import pandas as pd
import matplotlib.pyplot as plt

try:
    df = pd.read_csv('benchmark_summary.csv')
except FileNotFoundError:
    print("Error: benchmark_summary.csv not found.")
    exit(1)

# Filter for mixed mode
df_mixed = df[df['mode'] == 'mixed'].sort_values('threads')

fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(15, 6))
fig.suptitle('RedisLite Performance Scaling (Mixed Workload)', fontsize=16, fontweight='bold', y=1.02)

# Plot 1: QPS vs Threads
ax1.plot(df_mixed['threads'], df_mixed['qps'], marker='o', color='#2ca02c', linewidth=2.5, markersize=8)
ax1.set_title('Throughput vs. Concurrency', fontsize=14)
ax1.set_xlabel('Concurrent Client Threads', fontsize=12)
ax1.set_ylabel('Queries Per Second (QPS)', fontsize=12)
ax1.grid(True, linestyle='--', alpha=0.7)
ax1.set_xticks(df_mixed['threads'])

# Plot 2: Latency vs Threads (p50, p95, p99)
ax2.plot(df_mixed['threads'], df_mixed['p50'], label='p50', marker='s', color='#1f77b4', linewidth=2)
ax2.plot(df_mixed['threads'], df_mixed['p95'], label='p95', marker='^', color='#ff7f0e', linewidth=2)
ax2.plot(df_mixed['threads'], df_mixed['p99'], label='p99', marker='d', color='#d62728', linewidth=2)
ax2.set_title('Latency Degradation Under Load', fontsize=14)
ax2.set_xlabel('Concurrent Client Threads', fontsize=12)
ax2.set_ylabel('Latency (ms)', fontsize=12)
ax2.legend(fontsize=11)
ax2.grid(True, linestyle='--', alpha=0.7)
ax2.set_xticks(df_mixed['threads'])

plt.tight_layout()
plt.savefig('benchmark_graph.png', dpi=300, bbox_inches='tight')
print("Graph successfully saved as benchmark_graph.png!")