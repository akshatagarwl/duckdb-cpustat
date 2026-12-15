#pragma once

#include "duckdb.hpp"

namespace duckdb {
namespace cpustat {

//! Time one CPU has spent in one mode since boot.
struct CpuTime {
	int32_t cpu;
	//! An OpenTelemetry `cpu.mode`: user, nice, system, idle, iowait, interrupt or steal.
	string mode;
	double seconds;
};

//! Every logical CPU's cumulative time per mode. macOS reports user, nice, system and idle; Linux also
//! reports iowait, interrupt (irq and softirq) and steal.
vector<CpuTime> ReadCpuTimes();

//! The per-CPU lines of Linux's /proc/stat (`cpu0 ...`), in clock ticks of `ticks_per_second`.
vector<CpuTime> ParseProcStat(const string &text, double ticks_per_second);

} // namespace cpustat
} // namespace duckdb
