#define DUCKDB_EXTENSION_MAIN

#include "cpustat_extension.hpp"
#include "cpustat.hpp"

#include "duckdb.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/function/table_function.hpp"
#include "duckdb/main/settings.hpp"

namespace duckdb {

namespace {

//! Linux's USER_HZ, the unit of /proc/stat, on every architecture DuckDB builds for.
constexpr double PROC_STAT_TICKS_PER_SECOND = 100;

struct CpuTimesBindData : public TableFunctionData {
	bool from_text = false;
	string text;
};

struct CpuTimesState : public GlobalTableFunctionState {
	vector<cpustat::CpuTime> rows;
	idx_t offset = 0;
};

unique_ptr<FunctionData> Columns(vector<LogicalType> &types, vector<Identifier> &names) {
	names = {"cpu", "mode", "seconds"};
	types = {LogicalType::INTEGER, LogicalType::VARCHAR, LogicalType::DOUBLE};
	return make_uniq<CpuTimesBindData>();
}

unique_ptr<FunctionData> CpuTimesBind(ClientContext &, TableFunctionBindInput &, vector<LogicalType> &types,
                                      vector<Identifier> &names) {
	return Columns(types, names);
}

unique_ptr<FunctionData> FromTextBind(ClientContext &, TableFunctionBindInput &input, vector<LogicalType> &types,
                                      vector<Identifier> &names) {
	auto data = Columns(types, names);
	auto &bind = data->Cast<CpuTimesBindData>();
	bind.from_text = true;
	bind.text = input.inputs[0].IsNull() ? string() : StringValue::Get(input.inputs[0]);
	return data;
}

unique_ptr<GlobalTableFunctionState> CpuTimesInit(ClientContext &context, TableFunctionInitInput &input) {
	auto &bind = input.bind_data->Cast<CpuTimesBindData>();
	auto state = make_uniq<CpuTimesState>();
	if (bind.from_text) {
		state->rows = cpustat::ParseProcStat(bind.text, PROC_STAT_TICKS_PER_SECOND);
	} else {
		if (!Settings::Get<EnableExternalAccessSetting>(context)) {
			throw PermissionException("cpustat: reading CPU times is disabled because enable_external_access is false");
		}
		state->rows = cpustat::ReadCpuTimes();
	}
	return std::move(state);
}

void CpuTimesFunction(ClientContext &, TableFunctionInput &data, DataChunk &output) {
	auto &state = data.global_state->Cast<CpuTimesState>();
	idx_t count = 0;
	while (state.offset < state.rows.size() && count < STANDARD_VECTOR_SIZE) {
		auto &row = state.rows[state.offset++];
		output.data[0].Append(Value::INTEGER(row.cpu));
		output.data[1].Append(Value(row.mode));
		output.data[2].Append(Value::DOUBLE(row.seconds));
		count++;
	}
	output.CheckCardinality(count);
}

} // namespace

static void LoadInternal(ExtensionLoader &loader) {
	loader.RegisterFunction(TableFunction("cpu_times", {}, CpuTimesFunction, CpuTimesBind, CpuTimesInit));
	loader.RegisterFunction(TableFunction("cpu_times_from_proc_stat", {LogicalType::VARCHAR}, CpuTimesFunction,
	                                      FromTextBind, CpuTimesInit));
}

void CpustatExtension::Load(ExtensionLoader &loader) {
	LoadInternal(loader);
}

std::string CpustatExtension::Name() {
	return "cpustat";
}

std::string CpustatExtension::Version() const {
#ifdef EXT_VERSION_CPUSTAT
	return EXT_VERSION_CPUSTAT;
#else
	return "";
#endif
}

} // namespace duckdb

extern "C" {

DUCKDB_CPP_EXTENSION_ENTRY(cpustat, loader) {
	duckdb::LoadInternal(loader);
}
}
