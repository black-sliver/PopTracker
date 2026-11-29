// Test callbacks
// currently only tests checkForUpdateFromJSON and unhappy path in checkForUpdateFromURL

#include <chrono>
#include <string>
#include <gtest/gtest.h>
#include "../../src/packmanager/packmanager.h"
#include "../util/tempdir.hpp"


static TempDir tempDir;

namespace {
class TestPackManager final : public PackManager {
public:
    explicit TestPackManager(asio::io_service* io)
        : PackManager(io, tempDir.tempPath())
    {
    }

    void testJSON(const std::string& uid, const std::string& version, const std::string& data,
            const update_available_callback& cb, const no_update_available_callback& ncb)
    {
        checkForUpdateFromJSON(uid, version, data, cb, ncb, "test");
    }

    void testHTTP(const std::string& uid, const std::string& version, const std::string& url,
            const update_available_callback& cb, const no_update_available_callback& ncb)
    {
        checkForUpdateFromURL(uid, version, url, cb, ncb);
    }
};
}

TEST(PackManagerCallbackTest, UpdateAvailable)
{
    // Tests that cb is called when a new version is available.
    TestPackManager manager(nullptr); // JSON does not need asio
    const std::string uid = "test";
    const std::string oldVersion = "1.0.0";
    const std::string newVersion = "1.0.1";
    const std::string url = "https://example.com";
    const std::string sha256 = "0000000000000000000000000000000000000000000000000000000000000000";
    const nlohmann::json j = {
        {"versions", {
            {
                {"package_version", newVersion},
                {"download_url", url},
                {"sha256", sha256},
                {"changelog", {""}},
            }
        }}
    };
    bool cbTriggered = false;
    bool ncbTriggered = false;
    std::string eventUid;
    std::string eventVersion;
    std::string eventUrl;
    std::string eventSha256;

    manager.testJSON(uid, oldVersion, j.dump(),
        [&](const std::string& uid_, const std::string& version_, const std::string& url_, const std::string& sha256_) {
            cbTriggered = true;
            eventUid = uid_;
            eventVersion = version_;
            eventUrl = url_;
            eventSha256 = sha256_;
        },
        [&](auto&&...) {
            ncbTriggered = true;
        }
    );
    EXPECT_TRUE(cbTriggered);
    if (cbTriggered) {
        EXPECT_EQ(eventUid, uid);
        EXPECT_EQ(eventVersion, newVersion);
        EXPECT_EQ(eventUrl, url);
        EXPECT_EQ(eventSha256, sha256);
    }
    EXPECT_FALSE(ncbTriggered);
}

TEST(PackManagerCallbackTest, NoUpdateAvailableJSON)
{
    // Tests that cb is not called and ncb is called when no new version is available.
    // Also tests error messages written to log (stdout).
    TestPackManager manager(nullptr); // JSON does not need asio
    const std::string uid = "test";
    const std::string oldVersion = "1.0.0";
    const std::string url = "https://example.com";
    const std::string sha256 = "0000000000000000000000000000000000000000000000000000000000000000";
    const nlohmann::json jOld = {
        {"versions", {
            {
                {"package_version", oldVersion},
                {"download_url", url},
                {"sha256", sha256},
                {"changelog", {""}},
            }
        }}
    };
    const nlohmann::json jBad = {
        {"versions", {
            {
                {"package_version", oldVersion},
                {"download_url", url},
                {"sha256", sha256},
                // missing changelog
            }
        }}
    };

    bool cbTriggered;
    bool ncbTriggered;
    std::string msg;

    cbTriggered = false;
    ncbTriggered = false;
    testing::internal::CaptureStdout();
    manager.testJSON(uid, oldVersion, "not json", [&](auto&&...) {
        cbTriggered = true;
    }, [&](auto&&...) {
        ncbTriggered = true;
    });
    msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(cbTriggered) << "Invalid json called cb";
    EXPECT_TRUE(ncbTriggered) << "Invalid json didn't call ncb";
    EXPECT_FALSE(msg.find("parse error") == std::string::npos);

    cbTriggered = false;
    ncbTriggered = false;
    testing::internal::CaptureStdout();
    manager.testJSON(uid, oldVersion, jBad.dump(), [&](auto&&...) {
        cbTriggered = true;
    }, [&](auto&&...) {
        ncbTriggered = true;
    });
    msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(cbTriggered) << "Invalid schema called cb";
    EXPECT_TRUE(ncbTriggered) << "Invalid schema didn't call ncb";
    EXPECT_FALSE(msg.find("validation failed") == std::string::npos);
    EXPECT_FALSE(msg.find("Invalid") == std::string::npos);

    cbTriggered = false;
    ncbTriggered = false;
    testing::internal::CaptureStdout();
    manager.testJSON(uid, oldVersion, jOld.dump(), [&](auto&&...) {
        cbTriggered = true;
    }, [&](auto&&...) {
        ncbTriggered = true;
    });
    msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(cbTriggered) << "Old version called cb";
    EXPECT_TRUE(ncbTriggered) << "Old version didn't call ncb";
    // Should have printed "Already up to date!", but we just check for no "Invalid" in logs
    EXPECT_TRUE(msg.find("Invalid") == std::string::npos);
}

TEST(PackManagerCallbackTest, NoUpdateAvailableHTTP)
{
    // Tests that cb is not called and ncb is called when JSON download fails.
    // Also tests error messages written to log (stdout).
    asio::io_service io;
    TestPackManager manager(&io);
    bool cbTriggered = false;
    bool ncbTriggered = false;

    testing::internal::CaptureStdout();
    // hopefully nothing is listening on port 23456
    manager.testHTTP("test", "1.0.0", "http://127.0.0.1:23456", [&](auto&&...) {
        cbTriggered = true;
    }, [&](auto&&...) {
        ncbTriggered = true;
    });
    io.run_for(std::chrono::seconds(3)); // Windows CI runner takes ~2sec for failed connect
    const std::string msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(cbTriggered) << "Bad request triggered cb";
    EXPECT_TRUE(ncbTriggered) << "Bad request didn't trigger ncb";
    EXPECT_FALSE(msg.find("Could not fetch") == std::string::npos) << "Got: " << msg;
}
