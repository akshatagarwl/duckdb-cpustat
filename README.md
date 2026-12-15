# cpustat

A DuckDB extension that reads how long each CPU has spent in each mode since boot, on Linux and macOS.

```sql
LOAD cpustat;

-- Time per mode, all CPUs together
SELECT mode, sum(seconds) AS seconds FROM cpu_times() GROUP BY mode;

-- Utilization over one second: sample twice and compare
CREATE TEMP TABLE t0 AS SELECT * FROM cpu_times();
-- ... a second later ...
SELECT 1 - sum(t1.seconds - t0.seconds) FILTER (WHERE mode = 'idle') / sum(t1.seconds - t0.seconds)
       AS utilization
FROM cpu_times() t1 JOIN t0 USING (cpu, mode);
```

## Functions

### `cpu_times()`

One row per logical CPU and mode. The values are cumulative counters, like OpenTelemetry's
`system.cpu.time`: compare two samples to get utilization.

| Column | Type | Meaning |
|---|---|---|
| `cpu` | INTEGER | The logical CPU, from 0 |
| `mode` | VARCHAR | An OpenTelemetry `cpu.mode`: `user`, `nice`, `system`, `idle`, and on Linux also `iowait`, `interrupt` (irq plus softirq) and `steal` |
| `seconds` | DOUBLE | Time spent in that mode since boot |

macOS reports user, nice, system and idle (`host_processor_info`). Linux reads `/proc/stat`; its guest
time is already included in user and nice, so it has no row of its own. macOS keeps these counters in 32
bits of 10 ms ticks, so a CPU's idle time wraps after about 497 days of uptime.

### `cpu_times_from_proc_stat(text)`

The same columns, parsed from the text of a Linux `/proc/stat` (in 100 Hz ticks, Linux's `USER_HZ`). It
reads nothing outside the database, so it works on any platform and with `enable_external_access`
off.

## Safety

`cpu_times()` refuses to run when `enable_external_access` is false. It only reads counters; it starts
no processes.

## Building

```sh
git clone --recurse-submodules https://github.com/akshatagarwl/duckdb-cpustat
cd duckdb-cpustat
GEN=ninja make release
make test
```

The extension targets DuckDB v2.0.1 (the `duckdb` submodule). To load a local build into the DuckDB CLI,
start it with `-unsigned` and `LOAD 'build/release/extension/cpustat/cpustat.duckdb_extension'`.

## License

MIT
