// System headers first: DuckDB's helper.hpp redefines __restrict, which the macOS SDK uses.
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unistd.h>

#ifdef __APPLE__
#include <mach/mach.h>
#endif

#include "cpustat.hpp"

#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"

namespace duckdb {
namespace cpustat {

vector<CpuTime> ParseProcStat(const string &text, double ticks_per_second) {
	// /proc/stat columns after the name: user nice system idle iowait irq softirq steal guest guest_nice.
	// guest and guest_nice are already counted in user and nice.
	vector<CpuTime> result;
	std::istringstream lines(text);
	string line;
	while (std::getline(lines, line)) {
		if (line.size() < 4 || line.compare(0, 3, "cpu") != 0 || !std::isdigit(static_cast<unsigned char>(line[3]))) {
			continue;
		}
		std::istringstream fields(line);
		string name;
		fields >> name;
		auto cpu = static_cast<int32_t>(std::strtol(name.c_str() + 3, nullptr, 10));
		uint64_t value[8] = {0, 0, 0, 0, 0, 0, 0, 0};
		idx_t count = 0;
		while (count < 8 && fields >> value[count]) {
			count++;
		}
		if (count < 4) {
			continue;
		}
		auto add = [&](const char *mode, uint64_t ticks) {
			result.push_back({cpu, mode, static_cast<double>(ticks) / ticks_per_second});
		};
		add("user", value[0]);
		add("nice", value[1]);
		add("system", value[2]);
		add("idle", value[3]);
		if (count >= 5) {
			add("iowait", value[4]);
		}
		if (count >= 7) {
			add("interrupt", value[5] + value[6]);
		}
		if (count >= 8) {
			add("steal", value[7]);
		}
	}
	return result;
}

#if defined(__APPLE__)

vector<CpuTime> ReadCpuTimes() {
	auto host = mach_host_self();
	natural_t cpus = 0;
	processor_info_array_t info = nullptr;
	mach_msg_type_number_t info_count = 0;
	auto status = host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &cpus, &info, &info_count);
	mach_port_deallocate(mach_task_self(), host);
	if (status != KERN_SUCCESS) {
		throw IOException("cpustat: host_processor_info failed: %s", mach_error_string(status));
	}
	// Mach counts CPU time in ticks of the scheduler clock, which sysconf reports.
	auto ticks_per_second = static_cast<double>(sysconf(_SC_CLK_TCK));
	auto load = reinterpret_cast<processor_cpu_load_info_t>(info);
	vector<CpuTime> result;
	for (natural_t cpu = 0; cpu < cpus; cpu++) {
		auto &ticks = load[cpu].cpu_ticks;
		auto add = [&](const char *mode, unsigned int value) {
			result.push_back({static_cast<int32_t>(cpu), mode, value / ticks_per_second});
		};
		add("user", ticks[CPU_STATE_USER]);
		add("nice", ticks[CPU_STATE_NICE]);
		add("system", ticks[CPU_STATE_SYSTEM]);
		add("idle", ticks[CPU_STATE_IDLE]);
	}
	vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(info), info_count * sizeof(integer_t));
	return result;
}

#elif defined(__linux__)

vector<CpuTime> ReadCpuTimes() {
	std::ifstream file("/proc/stat");
	if (!file) {
		throw IOException("cpustat: could not read /proc/stat");
	}
	std::stringstream text;
	text << file.rdbuf();
	return ParseProcStat(text.str(), static_cast<double>(sysconf(_SC_CLK_TCK)));
}

#else

vector<CpuTime> ReadCpuTimes() {
	throw NotImplementedException("cpustat: only Linux and macOS are supported");
}

#endif

} // namespace cpustat
} // namespace duckdb
