#include "cli/BatchConfig.hpp"

#include "core/Paths.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <type_traits>
#include <utility>

namespace gbva::cli
{
namespace
{
// Ordered, so a config rewritten by "Save view to config" keeps the user's key order.
using Json = nlohmann::ordered_json;

template<class Value>
using Field = std::optional<Value> ChartEntry::*;

template<class Value, std::size_t KeyCount>
using FieldKeys = std::array<std::pair<std::string_view, Field<Value>>, KeyCount>;

constexpr FieldKeys<std::string, 17> text_keys = {{{"view", &ChartEntry::view},
                                                   {"filter", &ChartEntry::filter},
                                                   {"metric", &ChartEntry::metric},
                                                   {"aggregate", &ChartEntry::aggregate},
                                                   {"groupBy", &ChartEntry::group_by},
                                                   {"xScale", &ChartEntry::x_scale},
                                                   {"yScale", &ChartEntry::y_scale},
                                                   {"legend", &ChartEntry::legend},
                                                   {"style", &ChartEntry::style},
                                                   {"order", &ChartEntry::order},
                                                   {"title", &ChartEntry::title},
                                                   {"subtitle", &ChartEntry::subtitle},
                                                   {"xTitle", &ChartEntry::x_title},
                                                   {"yTitle", &ChartEntry::y_title},
                                                   {"theme", &ChartEntry::theme},
                                                   {"background", &ChartEntry::background},
                                                   {"textAs", &ChartEntry::text_as}}};
constexpr FieldKeys<int, 1> integer_keys = {{{"xArg", &ChartEntry::x_argument}}};
constexpr FieldKeys<bool, 5> flag_keys = {{{"horizontal", &ChartEntry::horizontal},
                                           {"bigO", &ChartEntry::big_o},
                                           {"errorBars", &ChartEntry::error_bars},
                                           {"valueLabels", &ChartEntry::value_labels},
                                           {"tooltips", &ChartEntry::tooltips}}};
constexpr FieldKeys<double, 2> number_keys = {{{"threshold", &ChartEntry::threshold}, {"scale", &ChartEntry::scale}}};

template<class Value>
bool HasType(const Json& value)
{
    if constexpr (std::is_same_v<Value, std::string>)
    {
        return value.is_string();
    }
    else if constexpr (std::is_same_v<Value, bool>)
    {
        return value.is_boolean();
    }
    else if constexpr (std::is_same_v<Value, int>)
    {
        return value.is_number_integer();
    }
    else
    {
        return value.is_number();
    }
}

template<class Value>
std::string_view TypeDescription()
{
    if constexpr (std::is_same_v<Value, std::string>)
    {
        return "text";
    }
    else if constexpr (std::is_same_v<Value, bool>)
    {
        return "true or false";
    }
    else if constexpr (std::is_same_v<Value, int>)
    {
        return "a whole number";
    }
    else
    {
        return "a number";
    }
}

// Empty when the key is not in this table.
template<class Value, std::size_t KeyCount>
std::optional<Expected<void, std::string>> AssignField(const FieldKeys<Value, KeyCount>& keys, std::string_view key,
                                                       const Json& value, ChartEntry& entry)
{
    const auto found = std::ranges::find(keys, key, &std::pair<std::string_view, Field<Value>>::first);
    if (found == keys.end())
        return std::nullopt;
    if (!HasType<Value>(value))
        return Expected<void, std::string>(Unexpected(std::format("\"{}\" must be {}", key, TypeDescription<Value>())));
    entry.*(found->second) = value.get<Value>();
    return Expected<void, std::string>();
}

Expected<void, std::string> ReadTextList(const Json& value, std::string_view key, std::vector<std::string>& texts)
{
    if (value.is_string())
    {
        texts = {value.get<std::string>()};
        return {};
    }
    if (!value.is_array() || !std::ranges::all_of(value, [](const Json& item) { return item.is_string(); }))
        return Unexpected(std::format("\"{}\" must be text or a list of texts", key));
    texts.clear();
    for (const Json& item : value)
    {
        texts.push_back(item.get<std::string>());
    }
    return {};
}

Expected<void, std::string> ReadSize(const Json& value, ChartEntry& entry)
{
    const bool is_pair =
        value.is_array() && value.size() == 2 && value[0].is_number_integer() && value[1].is_number_integer();
    if (!is_pair)
        return Unexpected(std::string("\"size\" must be [width, height]"));
    entry.width = value[0].get<int>();
    entry.height = value[1].get<int>();
    return {};
}

Expected<void, std::string> ApplyKey(const std::string& key, const Json& value, ChartEntry& entry)
{
    if (key == "input")
        return ReadTextList(value, key, entry.inputs);
    if (key == "hiddenFamilies")
        return ReadTextList(value, key, entry.hidden_families);
    if (key == "benchmarkOrder")
        return ReadTextList(value, key, entry.benchmark_order);
    if (key == "size")
        return ReadSize(value, entry);
    if (key == "out")
    {
        if (!value.is_string())
            return Unexpected(std::string("\"out\" must be text"));
        entry.out = value.get<std::string>();
        return {};
    }
    for (auto result : {AssignField(text_keys, key, value, entry), AssignField(integer_keys, key, value, entry),
                        AssignField(flag_keys, key, value, entry), AssignField(number_keys, key, value, entry)})
    {
        if (result)
            return *result;
    }
    return Unexpected(std::format("unknown key \"{}\"", key));
}

Expected<ChartEntry, std::string> ParseChartEntry(const Json& object, std::string_view location)
{
    if (!object.is_object())
        return Unexpected(std::format("{} must be an object", location));
    ChartEntry entry;
    for (const auto& [key, value] : object.items())
    {
        const Expected<void, std::string> applied = ApplyKey(key, value, entry);
        if (!applied)
            return Unexpected(std::format("{}: {}", location, applied.error()));
    }
    return entry;
}

template<class Value, std::size_t KeyCount>
void WriteFields(const FieldKeys<Value, KeyCount>& keys, const ChartEntry& entry, Json& object)
{
    for (const auto& [key, field] : keys)
    {
        if (entry.*field)
            object[std::string(key)] = *(entry.*field);
    }
}

Json ChartEntryToJson(const ChartEntry& entry)
{
    Json object = Json::object();
    if (entry.inputs.size() == 1)
    {
        object["input"] = entry.inputs.front();
    }
    else if (!entry.inputs.empty())
    {
        object["input"] = entry.inputs;
    }
    WriteFields(text_keys, entry, object);
    WriteFields(integer_keys, entry, object);
    WriteFields(flag_keys, entry, object);
    WriteFields(number_keys, entry, object);
    if (!entry.hidden_families.empty())
        object["hiddenFamilies"] = entry.hidden_families;
    if (!entry.benchmark_order.empty())
        object["benchmarkOrder"] = entry.benchmark_order;
    if (entry.width && entry.height)
        object["size"] = Json::array({*entry.width, *entry.height});
    if (entry.out)
        object["out"] = *entry.out;
    return object;
}

Expected<void, std::string> ReadCharts(const Json& charts, BatchConfig& config)
{
    if (!charts.is_array())
        return Unexpected(std::string("\"charts\" must be a list"));
    for (std::size_t i = 0; i < charts.size(); ++i)
    {
        auto chart = ParseChartEntry(charts[i], std::format("charts[{}]", i));
        if (!chart)
            return Unexpected(chart.error());
        config.charts.push_back(std::move(*chart));
    }
    return {};
}
}

Expected<BatchConfig, std::string> ParseBatchConfig(std::string_view json_text)
{
    Json document;
    try
    {
        document = Json::parse(json_text);
    }
    catch (const Json::exception& error)
    {
        return Unexpected(std::format("not valid JSON: {}", error.what()));
    }
    if (!document.is_object())
        return Unexpected(std::string("the config must be a JSON object"));

    BatchConfig config;
    for (const auto& [key, value] : document.items())
    {
        if (key == "defaults")
        {
            auto defaults = ParseChartEntry(value, "defaults");
            if (!defaults)
                return Unexpected(defaults.error());
            config.defaults = std::move(*defaults);
            continue;
        }
        if (key != "charts")
            return Unexpected(std::format(R"(unknown key "{}": use "defaults" and "charts")", key));
        const auto charts = ReadCharts(value, config);
        if (!charts)
            return Unexpected(charts.error());
    }
    return config;
}

std::string WriteBatchConfig(const BatchConfig& config)
{
    Json charts = Json::array();
    for (const ChartEntry& chart : config.charts)
    {
        charts.push_back(ChartEntryToJson(chart));
    }
    const Json document = {{"defaults", ChartEntryToJson(config.defaults)}, {"charts", std::move(charts)}};
    return document.dump(2) + "\n";
}

Expected<void, std::string> AppendChartToConfig(const std::filesystem::path& config_path, const ChartEntry& chart,
                                                const ChartEntry& defaults_for_new_file)
{
    BatchConfig config;
    config.defaults = defaults_for_new_file;
    if (std::filesystem::exists(config_path))
    {
        const auto text = ReadFileText(config_path);
        if (!text)
            return Unexpected(text.error());
        auto parsed = ParseBatchConfig(*text);
        if (!parsed)
            return Unexpected(std::format("{}: {}", PathToUtf8(config_path), parsed.error()));
        config = std::move(*parsed);
    }
    config.charts.push_back(chart);
    return WriteFileText(config_path, WriteBatchConfig(config));
}
}
