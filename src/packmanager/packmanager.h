#pragma once

#include <functional>
#include <map>
#include <string>
#include <nlohmann/json.hpp>
#include <valijson/schema.hpp>
#include <valijson/adapters/nlohmann_json_adapter.hpp>
#include "../core/fs.h"
#include "../core/pack.h"
#include "../core/signal.h"
#include "../http/http.h"
#include "../http/httpcache.h"


class PackManager : HTTPCache {
    typedef nlohmann::json json;
    typedef valijson::adapters::NlohmannJsonAdapter JsonSchemaAdapter;
public:
    typedef std::function<void(const std::string&, const std::string&, const std::string&, const std::string&)> update_available_callback;
    typedef std::function<void(const std::string&)> no_update_available_callback;
    typedef std::function<void(std::string, std::function<void(bool)>)> confirmation_callback;

    PackManager(asio::io_service *asio, const fs::path& workdir, const std::list<std::string>& httpDefaultHeaders={});
    PackManager(const PackManager&) = delete;

    bool addRepository(const std::string& url) {
        // only allow https:// for production and http://localhost/ for testing
        if (strncasecmp(url.c_str(), "https://", 8) != 0 &&
                strncasecmp(url.c_str(), "http://localhost/", 17) != 0)
            return false;
        // schedule update (fetched = false)
        _repositories[url] = false;
        return true;
    }

    bool checkForUpdate(const Pack* pack, const update_available_callback& cb=nullptr,
        const no_update_available_callback& ncb=nullptr)
    {
        if (!pack)
            return false;
        return checkForUpdate(pack->getUID(), pack->getVersion(), pack->getVersionsURL(), cb, ncb);
    }

    bool checkForUpdate(const std::string& uid, const std::string& version, const std::string& versions_url,
                        const update_available_callback& cb=nullptr, const no_update_available_callback& ncb=nullptr);
    
    void setConfirmationHandler(confirmation_callback f)
    {
        _confirmationHandler = std::move(f);
    }

    void getAvailablePacks(const std::function<void(const json&)>& cb);
    void ignoreUpdateSHA256(const std::string& uid, const std::string& sha256);
    void tempIgnoreSourceVersion(const std::string& uid, const std::string& version);
    void downloadUpdate(const std::string& url, const fs::path& install_dir,
            const std::string& validate_uid, const std::string& validate_version, const std::string& validate_sha256);

    Signal<const std::string&, const std::string&, const std::string&, const std::string&> onUpdateAvailable;
    Signal<const std::string&, int, int> onUpdateProgress;
    Signal<const std::string&, const fs::path&, const std::string&> onUpdateComplete;
    Signal<const std::string&, const std::string&> onUpdateFailed;

protected:
    void checkForUpdateFromURL(const std::string& uid, const std::string& version, const std::string& url, const update_available_callback& cb, const no_update_available_callback& ncb);
    void checkForUpdateFromJSON(const std::string& uid, const std::string& version, const std::string& data, const update_available_callback& cb, const no_update_available_callback& ncb, const std::string& url = "");

private:
    void updateRepository(const std::string& url, const std::function<void(bool)>& cb, bool alreadyModified=false);
    void updateRepositories(const std::function<void(bool)>& cb);
    void askConfirmation(const std::string& message, const std::function<void(bool)>& cb) const;
    void loadConf();
    void saveConf() const;
    void GetFile(const std::string& url, const fs::path& dest,
            const std::function<void(bool,const std::string&)>& cb,
            const std::function<void(int,int)>& progress, int followRedirect=3);

    fs::path _confFile;
    std::map<std::string, bool> _repositories;
    json _packs = json::object();
    json _conf = json::object();
    std::set<std::string> _trustedHosts; // hosts allowed to connect to for versions json
    std::set<std::string> _untrustedHosts; // user replied "no" when being asked to connect
    std::map<std::string, std::set<std::string>> _skippedVersions;
    confirmation_callback _confirmationHandler;
    std::map<std::string, std::set<std::string>> _ignoredSHA256;
    std::map<std::string, std::set<std::string>> _tempIgnoredSourceVersion;

    valijson::Schema _packsSchema;
    valijson::Schema _versionSchema;

    const json _packsSchemaJson = R"({
        "type": "object",
        "additionalProperties": {
            "type": "object",
            "properties": {
                "name": { "type": "string" },
                "author": { "type": "string" },
                "platform": { "type": "string" },
                "homepage": { "type": "string", "format": "uri" },
                "versions_url": { "type": "string", "format": "uri" },
                "description": { "type": "string" },
                "icon_url": { "type": "string", "format": "uri" }
            },
            "required": [
                "name",
                "author",
                "platform",
                "homepage",
                "versions_url",
                "description"
            ]
        }
    })"_json;
    const json _versionSchemaJson = R"({
        "type": "object",
        "properties": {
            "versions" : {
                "type": "array",
                "items": {
                    "type": "object",
                    "properties": {
                        "package_version": {
                            "type": "string"
                        },
                        "download_url": {
                            "type": ["string", "null"],
                            "format": "uri"
                        },
                        "sha256": {
                            "description": "SHA256 of the download as hex chars without spaces",
                            "type": "string",
                            "minLength": 64,
                            "maxLength": 64
                        },
                        "changelog": {
                            "type": "array",
                            "items": {
                                "type": "string"
                            }
                        }
                    },
                    "required": [
                        "package_version",
                        "download_url",
                        "changelog"
                    ],
                    "oneOf": [
                        {
                            "properties": {
                                "download_url": {
                                    "type": "null"
                                }
                            }
                        },
                        {
                            "required": ["sha256"]
                        }
                    ]
                }
            }
        },
        "required": [ "versions" ]
    })"_json;
};
