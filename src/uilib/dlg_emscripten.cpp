#include "dlg.h"
#include <cstdlib>
#include <emscripten.h>

namespace Ui {

EM_JS(char*, js_input_box, (const char* title, const char* message, const char* dflt), {
    var text = UTF8ToString(title);
    var msg = UTF8ToString(message);
    if (msg.length > 0) {
        text = text.length > 0 ? (text + "\n\n" + msg) : msg;
    }
    var res = window.prompt(text, UTF8ToString(dflt));
    if (res === null) {
        return 0;
    }
    var len = lengthBytesUTF8(res) + 1;
    var ptr = _malloc(len);
    stringToUTF8(res, ptr, len);
    return ptr;
});

EM_JS(void, js_alert, (const char* title, const char* message), {
    var text = UTF8ToString(title);
    var msg = UTF8ToString(message);
    if (msg.length > 0) {
        text = text.length > 0 ? (text + "\n\n" + msg) : msg;
    }
    window.alert(text);
});

EM_JS(int, js_confirm, (const char* title, const char* message), {
    var text = UTF8ToString(title);
    var msg = UTF8ToString(message);
    if (msg.length > 0) {
        text = text.length > 0 ? (text + "\n\n" + msg) : msg;
    }
    return window.confirm(text) ? 1 : 0;
});

bool Dlg::InputBox(const std::string& title, const std::string& message, const std::string& dflt, std::string& result, bool /*password*/)
{
    char* raw = js_input_box(title.c_str(), message.c_str(), dflt.c_str());
    if (!raw) {
        return false;
    }
    result = raw;
    std::free(raw);
    return true;
}

Dlg::Result Dlg::MsgBox(const std::string& title, const std::string& message, Buttons btns, Icon /*icon*/, Result /*dflt*/)
{
    if (btns == Buttons::OK) {
        js_alert(title.c_str(), message.c_str());
        return Result::OK;
    }
    int ok = js_confirm(title.c_str(), message.c_str());
    if (btns == Buttons::OKCancel) {
        return ok ? Result::OK : Result::Cancel;
    }
    return ok ? Result::Yes : Result::No;
}

bool Dlg::OpenFile(const std::string& /*title*/, const fs::path& /*dflt*/, const std::list<FileType>& /*types*/, fs::path& /*out*/, bool /*multi*/)
{
    return false;
}

bool Dlg::SaveFile(const std::string& /*title*/, const fs::path& /*dflt*/, const std::list<FileType>& /*types*/, fs::path& /*out*/)
{
    return false;
}

bool Dlg::hasGUI()
{
    return true;
}

} // namespace Ui
