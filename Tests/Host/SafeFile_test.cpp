#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "KernelTestDoubles.hpp"
#include "SafeFile.hpp"

// A power loss can fall anywhere in a save. These tests stop a save part way
// (the storage failing after so many bytes, or the steps done by hand up to
// the moment of the loss) and then start again, as the watch would.
//
// The tests of the helper itself. BCKYRD's race state has its own tests.

namespace {

using SDK::TestSupport::KernelFixture;

bool writeText(SDK::Interface::IFile& f, const std::string& text)
{
    size_t written = 0;
    return f.write(text.data(), text.size(), written) && written == text.size();
}

// -- The helper ---------------------------------------------------------------------

TEST(SafeFile, ASaveReplacesTheFileAndLeavesNoTmp)
{
    KernelFixture fx;
    fx.fileSystem.seedFile("a.json", "old");
    auto f = SafeFile::begin(fx.fileSystem, "a.json");
    ASSERT_TRUE(f);
    ASSERT_TRUE(writeText(*f, "new"));
    EXPECT_EQ(fx.fileSystem.readFile("a.json"), "old") << "untouched until the swap";
    ASSERT_TRUE(SafeFile::commit(fx.fileSystem, std::move(f), "a.json", true));
    EXPECT_EQ(fx.fileSystem.readFile("a.json"), "new");
    EXPECT_FALSE(fx.fileSystem.exist("a.json.tmp"));
}

TEST(SafeFile, AFailedWriteKeepsTheOldFile)
{
    KernelFixture fx;
    fx.fileSystem.seedFile("a.json", "old");
    auto f = SafeFile::begin(fx.fileSystem, "a.json");
    ASSERT_TRUE(f);
    writeText(*f, "half");
    EXPECT_FALSE(SafeFile::commit(fx.fileSystem, std::move(f), "a.json", false));
    EXPECT_EQ(fx.fileSystem.readFile("a.json"), "old");
    EXPECT_FALSE(fx.fileSystem.exist("a.json.tmp"));
}

TEST(SafeFile, AFailedCloseKeepsTheOldFile)
{
    KernelFixture fx;
    fx.fileSystem.seedFile("a.json", "old");
    fx.fileSystem.closeGate = [](const std::string& path) { return path != "a.json.tmp"; };
    auto f = SafeFile::begin(fx.fileSystem, "a.json");
    ASSERT_TRUE(f);
    writeText(*f, "new");
    EXPECT_FALSE(SafeFile::commit(fx.fileSystem, std::move(f), "a.json", true));
    EXPECT_EQ(fx.fileSystem.readFile("a.json"), "old");
}

TEST(SafeFile, RecoverFinishesASwapCutShort)
{
    // The power went between removing the old file and renaming the new one.
    KernelFixture fx;
    fx.fileSystem.seedFile("a.json.tmp", "new");
    SafeFile::recover(fx.fileSystem, "a.json");
    EXPECT_EQ(fx.fileSystem.readFile("a.json"), "new");
    EXPECT_FALSE(fx.fileSystem.exist("a.json.tmp"));

    // With both there, the power went before the swap: the old file stands,
    // and the next save writes over the .tmp.
    fx.fileSystem.seedFile("a.json.tmp", "half");
    SafeFile::recover(fx.fileSystem, "a.json");
    EXPECT_EQ(fx.fileSystem.readFile("a.json"), "new");
}

TEST(SafeFile, RemoveTakesTheTmpToo)
{
    KernelFixture fx;
    fx.fileSystem.seedFile("a.json", "x");
    fx.fileSystem.seedFile("a.json.tmp", "y");
    SafeFile::remove(fx.fileSystem, "a.json");
    EXPECT_FALSE(fx.fileSystem.exist("a.json"));
    EXPECT_FALSE(fx.fileSystem.exist("a.json.tmp"));
}

} // namespace
