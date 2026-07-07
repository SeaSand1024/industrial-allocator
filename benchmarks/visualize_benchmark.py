#!/usr/bin/env python3
"""
Visualize Memory Allocator Benchmark Results

Parses the output from benchmark_final.c and generates matplotlib charts
showing performance comparison.

Usage:
    python3 visualize_benchmark.py <benchmark_output.txt>
"""

import sys
import re
import os
from pathlib import Path

# Try to import matplotlib
try:
    import matplotlib
    matplotlib.use('Agg')  # Non-interactive backend
    import matplotlib.pyplot as plt
    import numpy as np
    HAS_MATPLOTLIB = True
except ImportError:
    HAS_MATPLOTLIB = False
    print("[WARN] matplotlib not installed, will use ASCII bar charts")


def parse_benchmark_output(text):
    """Parse benchmark output to extract metrics."""

    results = {
        'slab_perf': [],
        'sequential': [],
        'multithreaded': [],
        'working_set': [],
        'allocator_stats': {},
    }

    # Parse Test 1: Slab Allocator Performance
    in_test1 = False
    in_test2 = False
    in_test3 = False
    in_test4 = False
    current_size = 0
    for line in text.split('\n'):
        if 'TEST 1:' in line:
            in_test1 = True
            continue
        if 'TEST 2:' in line:
            in_test1 = False
            continue
        if in_test1:
            # Match "  Size X bytes"
            m = re.match(r'\s*Size\s+(\d+)\s+bytes\s*', line)
            if m:
                current_size = int(m.group(1))
            # Match industrial line
            m = re.match(r'\s*industrial:\s+(\d+\.\d+)\s+ms\s+(\d+)\s+ops/s\s+\(avg\s+(\d+\.\d+)\s+ns/op\)', line)
            if m:
                ms = float(m.group(1))
                ops = int(m.group(2))
                lat = float(m.group(3))
                results['slab_perf'].append({
                    'size': current_size,
                    'allocator': 'industrial',
                    'ms': ms,
                    'ops_per_sec': ops,
                    'latency_ns': lat,
                })
            m = re.match(r'\s*glibc:\s+(\d+\.\d+)\s+ms\s+(\d+)\s+ops/s\s+\(avg\s+(\d+\.\d+)\s+ns/op\)', line)
            if m:
                ms = float(m.group(1))
                ops = int(m.group(2))
                lat = float(m.group(3))
                results['slab_perf'].append({
                    'size': current_size,
                    'allocator': 'glibc',
                    'ms': ms,
                    'ops_per_sec': ops,
                    'latency_ns': lat,
                })

        # Parse Test 2: Sequential
        if 'Sequential ' in line and 'bytes' in line:
            m = re.match(r'\s*Sequential\s+(\d+)\s+bytes\s*', line)
            if m:
                current_size = int(m.group(1))
                in_test2 = True
                continue
        if 'TEST 3:' in line:
            in_test2 = False
        if in_test2 and 'bytes' not in line and len(line) > 0:
            m = re.match(r'\s*industrial:\s+(\d+\.\d+)\s+ms\s+(\d+)\s+ops/s', line)
            if m:
                results['sequential'].append({
                    'size': current_size,
                    'allocator': 'industrial',
                    'ms': float(m.group(1)),
                    'ops_per_sec': int(m.group(2)),
                })
            m = re.match(r'\s*glibc:\s+(\d+\.\d+)\s+ms\s+(\d+)\s+ops/s', line)
            if m:
                results['sequential'].append({
                    'size': current_size,
                    'allocator': 'glibc',
                    'ms': float(m.group(1)),
                    'ops_per_sec': int(m.group(2)),
                })

        # Parse Test 3: Multithreaded
        if 'TEST 3:' in line:
            in_test3 = True
            continue
        if 'TEST 4:' in line:
            in_test3 = False
        if in_test3 and line.strip():
            m = re.match(r'\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+\.\d+)x', line)
            if m:
                threads = int(m.group(1))
                ind = int(m.group(2))
                sys = int(m.group(3))
                ratio = float(m.group(4))
                results['multithreaded'].append({
                    'threads': threads,
                    'industrial': ind,
                    'glibc': sys,
                    'ratio': ratio,
                })

        # Parse Test 4: Working Set
        if 'TEST 4:' in line:
            in_test4 = True
            continue
        if in_test4 and line.strip():
            m = re.match(r'\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+\.\d+)x', line)
            if m:
                ws = int(m.group(1))
                ind = int(m.group(2))
                sys = int(m.group(3))
                ratio = float(m.group(4))
                results['working_set'].append({
                    'working_set': ws,
                    'industrial': ind,
                    'glibc': sys,
                    'ratio': ratio,
                })

    return results


def ascii_bar_chart(data, title, xlabel, ylabel, width=60):
    """Generate ASCII bar chart."""
    max_val = max(d['value'] for d in data)
    lines = [f"\n{title}", '=' * width, ""]

    if not data:
        return '\n'.join(lines + ["(no data)"])

    # Find max label width
    max_label = max(len(d['label']) for d in data)

    for d in data:
        label = d['label'].ljust(max_label + 2)
        value = d['value']

        # Calculate bar length
        bar_len = int((value / max_val) * (width - max_label - 15)) if max_val > 0 else 0
        bar = '█' * bar_len

        # Format value
        if value > 1e9:
            val_str = f"{value/1e9:.2f}G"
        elif value > 1e6:
            val_str = f"{value/1e6:.2f}M"
        elif value > 1e3:
            val_str = f"{value/1e3:.2f}K"
        else:
            val_str = f"{value:.0f}"

        lines.append(f"  {label} │{bar} │ {val_str}")

    lines.extend(["", "=" * width])
    return '\n'.join(lines)


def print_summary(results):
    """Print text-based summary."""
    print("\n" + "=" * 70)
    print("  Industrial Memory Allocator - Benchmark Summary")
    print("=" * 70)

    # Slab performance
    print("\n┌─────────────────────────────────────────────────────────────────┐")
    print("│ Test 1: Slab Performance (ops/sec, higher = better)            │")
    print("├─────────────────────────────────────────────────────────────────┤")
    print("│  Size       industrial          glibc           Ratio            │")
    print("├─────────────────────────────────────────────────────────────────┤")

    ind_lookup = {r['size']: r for r in results['slab_perf'] if r['allocator'] == 'industrial'}
    sys_lookup = {r['size']: r for r in results['slab_perf'] if r['allocator'] == 'glibc'}

    for size, ind in sorted(ind_lookup.items()):
        sys_r = sys_lookup.get(size, {})
        if sys_r:
            ratio = sys_r['ops_per_sec'] / ind['ops_per_sec'] if ind['ops_per_sec'] > 0 else 0
            print(f"│  {size:>4}B    {ind['ops_per_sec']:>15,}   {sys_r['ops_per_sec']:>15,}   "
                  f"{ratio:>10.1f}x slower │")
    print("└─────────────────────────────────────────────────────────────────┘")

    # Multi-threaded
    if results['multithreaded']:
        print("\n┌─────────────────────────────────────────────────────────────────┐")
        print("│ Test 2: Multi-Threaded Scaling (128B)                         │")
        print("├─────────────────────────────────────────────────────────────────┤")
        print("│  Threads  industrial ops/s   glibc ops/s      Ratio            │")
        print("├─────────────────────────────────────────────────────────────────┤")
        for r in results['multithreaded']:
            print(f"│  {r['threads']:>5}    {r['industrial']:>15,}   {r['glibc']:>15,}   "
                  f"{r['ratio']:>10.2f}x │")
        print("└─────────────────────────────────────────────────────────────────┘")

    # Working set
    if results['working_set']:
        print("\n┌─────────────────────────────────────────────────────────────────┐")
        print("│ Test 3: Working Set Behavior (64B)                              │")
        print("├─────────────────────────────────────────────────────────────────┤")
        print("│  Working Set  industrial    glibc         Ratio               │")
        print("├─────────────────────────────────────────────────────────────────┤")
        for r in results['working_set']:
            print(f"│  {r['working_set']:>10}   {r['industrial']:>10,}  {r['glibc']:>10,}    "
                  f"{r['ratio']:>10.2f}x │")
        print("└─────────────────────────────────────────────────────────────────┘")


def generate_charts(results, output_dir):
    """Generate matplotlib charts if available."""
    if not HAS_MATPLOTLIB:
        print("\n[INFO] Skipping chart generation (matplotlib not available)")
        return []

    output_dir = Path(output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)
    generated_files = []

    # Chart 1: Slab performance comparison
    if results['slab_perf']:
        sizes = sorted(set(r['size'] for r in results['slab_perf']))
        ind_ops = [next(r['ops_per_sec'] for r in results['slab_perf']
                       if r['size'] == s and r['allocator'] == 'industrial') for s in sizes]
        sys_ops = [next(r['ops_per_sec'] for r in results['slab_perf']
                       if r['size'] == s and r['allocator'] == 'glibc') for s in sizes]

        fig, ax = plt.subplots(figsize=(10, 6))
        x = np.arange(len(sizes))
        width = 0.35
        ax.bar(x - width/2, ind_ops, width, label='Industrial', color='#4CAF50', alpha=0.8)
        ax.bar(x + width/2, sys_ops, width, label='glibc', color='#2196F3', alpha=0.8)
        ax.set_xlabel('Allocation Size (bytes)', fontsize=12)
        ax.set_ylabel('Throughput (ops/sec)', fontsize=12)
        ax.set_title('Slab Allocator Performance\n(alloc-free pairs)', fontsize=14)
        ax.set_xticks(x)
        ax.set_xticklabels([f'{s}B' for s in sizes])
        ax.legend()
        ax.grid(True, alpha=0.3)
        ax.set_yscale('log')
        plt.tight_layout()
        out1 = output_dir / 'slab_performance.png'
        plt.savefig(out1, dpi=100)
        plt.close()
        generated_files.append(str(out1))
        print(f"  [+] Chart saved: {out1}")

    # Chart 2: Multi-threaded scaling
    if results['multithreaded']:
        threads = [r['threads'] for r in results['multithreaded']]
        ind = [r['industrial'] for r in results['multithreaded']]
        sys = [r['glibc'] for r in results['multithreaded']]

        fig, ax = plt.subplots(figsize=(10, 6))
        ax.plot(threads, ind, 'o-', label='Industrial', linewidth=2, markersize=10, color='#4CAF50')
        ax.plot(threads, sys, 's-', label='glibc', linewidth=2, markersize=10, color='#2196F3')
        ax.set_xlabel('Number of Threads', fontsize=12)
        ax.set_ylabel('Throughput (ops/sec)', fontsize=12)
        ax.set_title('Multi-Threaded Scaling (128 bytes)', fontsize=14)
        ax.legend(fontsize=12)
        ax.grid(True, alpha=0.3)
        ax.set_yscale('log')
        plt.tight_layout()
        out2 = output_dir / 'multithreaded_scaling.png'
        plt.savefig(out2, dpi=100)
        plt.close()
        generated_files.append(str(out2))
        print(f"  [+] Chart saved: {out2}")

    # Chart 3: Working set behavior
    if results['working_set']:
        ws = [r['working_set'] for r in results['working_set']]
        ind = [r['industrial'] for r in results['working_set']]
        sys = [r['glibc'] for r in results['working_set']]

        fig, ax = plt.subplots(figsize=(10, 6))
        x = np.arange(len(ws))
        width = 0.35
        ax.bar(x - width/2, ind, width, label='Industrial', color='#4CAF50', alpha=0.8)
        ax.bar(x + width/2, sys, width, label='glibc', color='#2196F3', alpha=0.8)
        ax.set_xlabel('Working Set Size', fontsize=12)
        ax.set_ylabel('Throughput (ops/sec)', fontsize=12)
        ax.set_title('Working Set Behavior (64 bytes)', fontsize=14)
        ax.set_xticks(x)
        ax.set_xticklabels([str(w) for w in ws])
        ax.legend()
        ax.grid(True, alpha=0.3)
        ax.set_yscale('log')
        plt.tight_layout()
        out3 = output_dir / 'working_set.png'
        plt.savefig(out3, dpi=100)
        plt.close()
        generated_files.append(str(out3))
        print(f"  [+] Chart saved: {out3}")

    # Chart 4: Latency comparison
    if results['slab_perf']:
        sizes = sorted(set(r['size'] for r in results['slab_perf']))
        ind_lat = [next(r['latency_ns'] for r in results['slab_perf']
                       if r['size'] == s and r['allocator'] == 'industrial') for s in sizes]
        sys_lat = [next(r['latency_ns'] for r in results['slab_perf']
                       if r['size'] == s and r['allocator'] == 'glibc') for s in sizes]

        fig, ax = plt.subplots(figsize=(10, 6))
        x = np.arange(len(sizes))
        width = 0.35
        ax.bar(x - width/2, ind_lat, width, label='Industrial', color='#4CAF50', alpha=0.8)
        ax.bar(x + width/2, sys_lat, width, label='glibc', color='#2196F3', alpha=0.8)
        ax.set_xlabel('Allocation Size (bytes)', fontsize=12)
        ax.set_ylabel('Avg Latency (ns)', fontsize=12)
        ax.set_title('Average Latency Comparison\n(lower = better)', fontsize=14)
        ax.set_xticks(x)
        ax.set_xticklabels([f'{s}B' for s in sizes])
        ax.legend()
        ax.grid(True, alpha=0.3)
        ax.set_yscale('log')
        plt.tight_layout()
        out4 = output_dir / 'latency_comparison.png'
        plt.savefig(out4, dpi=100)
        plt.close()
        generated_files.append(str(out4))
        print(f"  [+] Chart saved: {out4}")

    return generated_files


def main():
    if len(sys.argv) < 2:
        print("Usage: python3 visualize_benchmark.py <benchmark_output.txt>")
        sys.exit(1)

    benchmark_file = sys.argv[1]
    output_dir = sys.argv[2] if len(sys.argv) > 2 else "benchmark_charts"

    # Read benchmark output
    if not os.path.exists(benchmark_file):
        print(f"File not found: {benchmark_file}")
        sys.exit(1)

    print(f"\n[*] Reading benchmark output: {benchmark_file}")
    with open(benchmark_file) as f:
        text = f.read()

    # Parse results
    print("[*] Parsing benchmark results...")
    results = parse_benchmark_output(text)

    # Print text summary
    print_summary(results)

    # Generate ASCII bar charts
    if results['slab_perf']:
        # Combine industrial + glibc for each size
        ind_lookup = {r['size']: r for r in results['slab_perf'] if r['allocator'] == 'industrial'}
        sys_lookup = {r['size']: r for r in results['slab_perf'] if r['allocator'] == 'glibc'}
        chart_data = []
        for size in sorted(ind_lookup.keys()):
            chart_data.append({'label': f"{size}B (industrial)", 'value': ind_lookup[size]['ops_per_sec']})
            chart_data.append({'label': f"{size}B (glibc)     ", 'value': sys_lookup[size]['ops_per_sec']})
        print(ascii_bar_chart(chart_data, "Slab Allocator Throughput (ops/s)", "Test", "Throughput"))

    # Generate matplotlib charts
    print("\n[*] Generating visualization charts...")
    files = generate_charts(results, output_dir)

    if files:
        print(f"\n[+] Generated {len(files)} chart(s) in: {output_dir}/")
        for f in files:
            print(f"     {f}")

    print("\n[+] Done!")


if __name__ == '__main__':
    main()