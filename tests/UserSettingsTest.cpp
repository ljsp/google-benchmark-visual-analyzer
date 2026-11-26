#include "core/UserSettings.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <format>

namespace gbva::tests
{
namespace
{
TEST(UserSettingsTest, RoundTripsThroughTheIniText)
{
    UserSettings settings;
    settings.gui_theme = "light";
    settings.recent_files = {R"(C:\results\after.json)", R"(C:\résultats\before.json)"};

    EXPECT_EQ(ParseUserSettings(FormatUserSettings(settings)), settings);
}

TEST(UserSettingsTest, IgnoresUnknownLinesAndCarriageReturns)
{
    const UserSettings settings = ParseUserSettings(
        "[Settings]\r\nTheme=light\r\nFuture=1\r\n[Other]\r\nFile=x.json\r\n[RecentFiles]\r\nFile=a.json\r\n");

    EXPECT_EQ(settings.gui_theme, "light");
    ASSERT_EQ(settings.recent_files.size(), 1U);
    EXPECT_EQ(settings.recent_files.front(), "a.json");
}

TEST(UserSettingsTest, KeepsRecentFilesUniqueNewestFirstAndBounded)
{
    std::vector<std::string> recent_files;
    for (std::size_t i = 0; i <= constants::recent_file_limit; ++i)
    {
        AddRecentFile(recent_files, std::format("file{}.json", i));
    }
    AddRecentFile(recent_files, "file5.json");

    EXPECT_EQ(recent_files.size(), constants::recent_file_limit);
    EXPECT_EQ(recent_files.front(), "file5.json");
    EXPECT_EQ(std::ranges::count(recent_files, "file5.json"), 1);
    EXPECT_EQ(std::ranges::find(recent_files, "file0.json"), recent_files.end());
}
}
}
