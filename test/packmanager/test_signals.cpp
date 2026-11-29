// Test signals
// currently only onUpdateAvailable can be tested easily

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

    void testJSON(const std::string& uid, const std::string& version, const std::string& data)
    {
        checkForUpdateFromJSON(uid, version, data, nullptr, nullptr, "test");
    }

    void testHTTP(const std::string& uid, const std::string& version, const std::string& url)
    {
        checkForUpdateFromURL(uid, version, url, nullptr, nullptr);
    }
};
}

TEST(PackManagerSignalTest, OnUpdateAvailableTriggers)
{
    // Tests that OnUpdateAvailable is triggered when a new version is available.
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
    bool eventTriggered = false;
    std::string eventUid;
    std::string eventVersion;
    std::string eventUrl;
    std::string eventSha256;
    manager.onUpdateAvailable += {this,
        [&](void*, const std::string& uid_, const std::string& version_, const std::string& url_, const std::string& sha256_)
        {
            eventTriggered = true;
            eventUid = uid_;
            eventVersion = version_;
            eventUrl = url_;
            eventSha256 = sha256_;
        }
    };
    manager.testJSON(uid, oldVersion, j.dump());
    EXPECT_TRUE(eventTriggered);
    if (eventTriggered) {
        EXPECT_EQ(eventUid, uid);
        EXPECT_EQ(eventVersion, newVersion);
        EXPECT_EQ(eventUrl, url);
        EXPECT_EQ(eventSha256, sha256);
    }
}

TEST(PackManagerSignalTest, OnUpdateAvailableDoesNotTriggerJSON)
{
    // Tests that OnUpdateAvailable is not triggered when no new version is available.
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

    bool eventTriggered;
    std::string msg;
    manager.onUpdateAvailable += {this,
        [&](void*, const std::string&, const std::string&, const std::string&, const std::string&)
        {
            eventTriggered = true;
        }
    };

    eventTriggered = false;
    testing::internal::CaptureStdout();
    manager.testJSON(uid, oldVersion, "not json");
    msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(eventTriggered) << "Invalid json triggered onUpdateAvailable";
    EXPECT_FALSE(msg.find("parse error") == std::string::npos);

    eventTriggered = false;
    testing::internal::CaptureStdout();
    manager.testJSON(uid, oldVersion, jBad.dump());
    msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(eventTriggered) << "Invalid schema triggered onUpdateAvailable";
    EXPECT_FALSE(msg.find("validation failed") == std::string::npos);
    EXPECT_FALSE(msg.find("Invalid") == std::string::npos);

    eventTriggered = false;
    testing::internal::CaptureStdout();
    manager.testJSON(uid, oldVersion, jOld.dump());
    msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(eventTriggered) << "Old version triggered onUpdateAvailable";
    // Should have printed "Already up to date!", but we just check for no "Invalid" in logs
    EXPECT_TRUE(msg.find("Invalid") == std::string::npos);
}

TEST(PackManagerSignalTest, OnUpdateAvailableDoesNotTriggerHTTP)
{
    // Tests that OnUpdateAvailable is not triggered when JSON download fails.
    // Also tests error messages written to log (stdout).
    asio::io_service io;
    TestPackManager manager(&io);
    bool eventTriggered = false;
    manager.onUpdateAvailable += {this,
        [&](void*, const std::string&, const std::string&, const std::string&, const std::string&)
        {
            eventTriggered = true;
        }
    };

    testing::internal::CaptureStdout();
    // hopefully nothing is listening on port 23456
    manager.testHTTP("test", "1.0.0", "http://127.0.0.1:23456");
    io.run_for(std::chrono::seconds(3)); // Windows CI runner takes ~2sec for failed connect
    const std::string msg = testing::internal::GetCapturedStdout();
    EXPECT_FALSE(eventTriggered) << "Bad request triggered onUpdateAvailable";
    EXPECT_FALSE(msg.find("Could not fetch") == std::string::npos) << "Got: " << msg;
}
