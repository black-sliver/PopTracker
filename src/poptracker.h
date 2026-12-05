#ifndef _POPTRACKER_H
#define _POPTRACKER_H

#ifdef __EMSCRIPTEN__
#ifndef WITHOUT_UPDATE_CHECK
#define WITHOUT_UPDATE_CHECK
#endif
#endif

#include <version.h>
#include "app.h"
#include "uilib/ui.h"
#include "ui/defaulttrackerwindow.h"
#include "ui/broadcastwindow.h"
#include "ui/settingswindow.h"
#include <luaglue/luapp.h>
#include "core/pack.h"
#include "core/tracker.h"
#include "core/scripthost.h"
#include "core/imagereference.h"
#include "core/version.h"
#include "ap/archipelago.h"
#ifndef __EMSCRIPTEN__
#include "appupdater/appupdater.hpp"
#include "packmanager/packmanager.h"
#else
#include <functional>
struct PackManager {
    using confirmation_callback = std::function<void(const std::string&, std::function<void(bool)>)>;
};
#endif
#include "luasandbox/luapackio.h"
#include <chrono>
#include <nlohmann/json.hpp>

class PopTracker final : public App {
private:
    Ui::Ui *_ui = nullptr;
    Ui::DefaultTrackerWindow *_win = nullptr;
    Ui::BroadcastWindow *_broadcast = nullptr;
    Ui::SettingsWindow *_settings = nullptr;
    nlohmann::json _args;
    nlohmann::json _config;
    nlohmann::json _oldConfig;
    nlohmann::json _colors;
    bool _isPortable = false;
    
    lua_State* _L = nullptr;
    LuaPackIO *_luaio = nullptr;
    Tracker *_tracker = nullptr;
    ScriptHost *_scriptHost = nullptr;
    Archipelago *_archipelago = nullptr;
    Pack *_pack = nullptr;
    ImageReference _imageReference;
    bool _autoTrackerAllDisabled = false;
    std::map<std::string, bool> _autoTrackerDisabled;
#ifndef __EMSCRIPTEN__
    asio::io_service *_asio = nullptr;
    PackManager *_packManager = nullptr;
#endif
    std::list<std::string> _httpDefaultHeaders;
#ifndef WITHOUT_UPDATE_CHECK
    std::unique_ptr<pop::AppUpdater> _appUpdater;
#endif
    fs::path _exportFile;
    std::string _exportUID;
    fs::path _exportDir;
    fs::path _homePackDir; /// used as fall-back if writing to default fails
    std::set<std::string> _debugFlags;
    std::set<std::string> _defaultDebugFlags;

    unsigned _frames = 0;
    unsigned _maxFrameTime = 0;
    std::chrono::steady_clock::time_point _fpsTimer;
    std::chrono::steady_clock::time_point _frameTimer;
    
    fs::path _newPack;
    std::string _newVariant;
    bool _newTrackerLoadAutosave = false;
    std::chrono::steady_clock::time_point _autosaveTimer;

    std::string _atUri, _atSlot, _atPassword;
    bool _apConnectPending = false;
    std::string _apHostFromArgs, _apSlotFromArgs;

    bool loadTracker(const fs::path& pack, const std::string& variant, bool loadAutosave=true);
    void unloadTracker();
    void reloadTracker(bool force=false);
    void loadState(const fs::path& filename);
    void showBroadcast();
    void toggleAlwaysOnTop();

    fs::path getPackInstallDir() const;

    bool saveConfig();

    static int global_index(lua_State* L);
    static int global_newindex(lua_State* L);
    static void global_wrap(lua_State* L, PopTracker* self);

public:
    PopTracker(int argc, char** argv, bool cli=false, const json& args=nullptr);
    virtual ~PopTracker();

    bool scheduleLoadTracker(const fs::path& pack, const std::string& variant, bool loadAutosave=true);
    bool ListPacks(PackManager::confirmation_callback confirm = nullptr, bool installable = true);
    bool InstallPack(const std::string& uid, PackManager::confirmation_callback confirm = nullptr);

    static constexpr std::initializer_list<const char*> ALL_DEBUG_FLAGS = {"errors", "fps"};

    static constexpr const char APPNAME[] = "PopTracker";
    static constexpr const char VERSION_STRING[] = APP_VERSION_STRING;
    static const Version VERSION;
    static constexpr int AUTOSAVE_INTERVAL = 60; // 1 minute

protected:
    virtual bool start();
    virtual bool frame();
};

#endif // _POPTRACKER_H
