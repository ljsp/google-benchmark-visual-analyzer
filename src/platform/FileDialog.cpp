#include "platform/FileDialog.hpp"

#include "core/Paths.hpp"

#include <nfd.h>

namespace gbva::platform
{
namespace
{
// NFD_Init sets up COM on Windows; one session per dialog keeps that scoped to the call.
class NfdSession
{
public:
    NfdSession()
        : is_initialized(NFD_Init() == NFD_OKAY)
    {
    }

    ~NfdSession()
    {
        if (is_initialized)
            NFD_Quit();
    }

    NfdSession(const NfdSession&) = delete;
    NfdSession& operator=(const NfdSession&) = delete;
    NfdSession(NfdSession&&) = delete;
    NfdSession& operator=(NfdSession&&) = delete;

    bool IsInitialized() const
    {
        return is_initialized;
    }

private:
    bool is_initialized;
};

std::vector<nfdu8filteritem_t> MakeFilterItems(std::span<const FileFilter> filters)
{
    std::vector<nfdu8filteritem_t> filter_items;
    for (const FileFilter& filter : filters)
    {
        filter_items.push_back({filter.name.c_str(), filter.extensions.c_str()});
    }
    return filter_items;
}

std::string DescribeNfdError()
{
    const char* error = NFD_GetError();
    return error == nullptr ? std::string("the file dialog failed") : std::string(error);
}

std::vector<std::filesystem::path> CollectPaths(const nfdpathset_t* path_set)
{
    std::vector<std::filesystem::path> paths;
    nfdpathsetsize_t path_count = 0;
    if (NFD_PathSet_GetCount(path_set, &path_count) != NFD_OKAY)
        return paths;
    for (nfdpathsetsize_t i = 0; i < path_count; ++i)
    {
        nfdu8char_t* path = nullptr;
        if (NFD_PathSet_GetPathU8(path_set, i, &path) != NFD_OKAY)
            continue;
        paths.push_back(PathFromUtf8(path));
        NFD_PathSet_FreePathU8(path);
    }
    return paths;
}
}

Expected<std::vector<std::filesystem::path>, std::string> ShowOpenDialog(std::span<const FileFilter> filters)
{
    const NfdSession session;
    if (!session.IsInitialized())
        return Unexpected(DescribeNfdError());

    const std::vector<nfdu8filteritem_t> filter_items = MakeFilterItems(filters);
    const nfdpathset_t* path_set = nullptr;
    const nfdresult_t result = NFD_OpenDialogMultipleU8(&path_set, filter_items.data(),
                                                        static_cast<nfdfiltersize_t>(filter_items.size()), nullptr);
    if (result == NFD_CANCEL)
        return std::vector<std::filesystem::path>();
    if (result != NFD_OKAY)
        return Unexpected(DescribeNfdError());

    std::vector<std::filesystem::path> paths = CollectPaths(path_set);
    NFD_PathSet_Free(path_set);
    return paths;
}

Expected<std::optional<std::filesystem::path>, std::string> ShowSaveDialog(std::span<const FileFilter> filters,
                                                                           std::string_view default_name)
{
    const NfdSession session;
    if (!session.IsInitialized())
        return Unexpected(DescribeNfdError());

    const std::vector<nfdu8filteritem_t> filter_items = MakeFilterItems(filters);
    const std::string default_name_text(default_name);
    nfdu8char_t* path = nullptr;
    const nfdresult_t result =
        NFD_SaveDialogU8(&path, filter_items.data(), static_cast<nfdfiltersize_t>(filter_items.size()), nullptr,
                         default_name_text.c_str());
    if (result == NFD_CANCEL)
        return std::optional<std::filesystem::path>();
    if (result != NFD_OKAY)
        return Unexpected(DescribeNfdError());

    std::filesystem::path saved_path = PathFromUtf8(path);
    NFD_FreePathU8(path);
    return std::optional<std::filesystem::path>(std::move(saved_path));
}
}
