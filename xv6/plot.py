import matplotlib.pyplot as plt
import sys
import collections

def main():
    if len(sys.argv) < 2:
        print("Usage: python3 plot.py <data.txt>")
        print("Your data.txt should have lines in the format: <tick> <pid> <queue_id>")
        sys.exit(1)

    filename = sys.argv[1]
    
    # Store data as pid -> (ticks_list, prio_list)
    process_data = collections.defaultdict(lambda: ([], []))
    
    with open(filename, 'r') as f:
        for line in f:
            parts = line.strip().split()
            if len(parts) >= 3:
                try:
                    tick = int(parts[0])
                    pid = int(parts[1])
                    prio = int(parts[2])
                    process_data[pid][0].append(tick)
                    process_data[pid][1].append(prio)
                except ValueError:
                    continue

    plt.figure(figsize=(12, 6))
    
    for pid, (ticks, prios) in process_data.items():
        # Scatter plot for data points, and connect them with a thin line
        plt.scatter(ticks, prios, label=f'PID {pid}', s=15)
        plt.step(ticks, prios, where='post', alpha=0.3, linewidth=1)

    plt.yticks([0, 1, 2, 3], ['Queue 0', 'Queue 1', 'Queue 2', 'Queue 3'])
    plt.xlabel('Time Elapsed (ticks)')
    plt.ylabel('Queue ID')
    plt.title('MLFQ Scheduler Timeline (Priority Boost every 48 ticks)')
    
    # Add vertical lines to show priority boosts clearly
    if process_data:
        max_tick = max([max(ticks) for ticks, _ in process_data.values()])
        for tick in range(48, max_tick + 1, 48):
            plt.axvline(x=tick, color='red', linestyle='--', alpha=0.7, linewidth=2, label='Priority Boost' if tick == 48 else "")
            
    # Invert Y axis so Queue 0 (highest priority) is at the top
    plt.gca().invert_yaxis()
    
    # Watermark
    plt.text(
        0.5, 
        0.5, 
        "yagna.saradava", 
        transform=plt.gca().transAxes,
        fontsize=50, 
        color='gray', 
        alpha=0.2,
        ha='center', 
        va='center', 
        rotation=20
    )
             
    plt.legend(bbox_to_anchor=(1.05, 1), loc='upper left')
    plt.grid(True, linestyle='--', alpha=0.5)
    plt.tight_layout()
    plt.savefig('mlfq_plot.png', dpi=1024)

if __name__ == '__main__':
    main()
