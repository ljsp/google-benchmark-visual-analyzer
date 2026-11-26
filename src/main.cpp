#include "app/Application.hpp"
#include "core/Paths.hpp"

#include <CLI/CLI.hpp>

#include <filesystem>
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    CLI::App command_line{"Google Benchmark Visual Analyzer: charts for Google Benchmark JSON output", "gbva"};
    argv = command_line.ensure_utf8(argv);

    std::vector<std::string> file_arguments;
    command_line.add_option("files", file_arguments, "Google Benchmark JSON files to open in the GUI");

    // CLI11 reports parse errors by throwing; this macro catches them and prints usage.
    CLI11_PARSE(command_line, argc, argv);

    std::vector<std::filesystem::path> file_paths;
    file_paths.reserve(file_arguments.size());
    for (const std::string& file_argument : file_arguments)
    {
        file_paths.push_back(gbva::PathFromUtf8(file_argument));
    }
    return gbva::app::RunGui(file_paths);
}
