#include "imagefilter.h"
#include <cstdio>
#include <cstdlib>
#include "colorhelper.h"
#include "imghelper.h"
#include "widget.h"

namespace Ui {

static float tryParseFloat(const std::string& s, const float defaultVal, const float minVal, const float maxVal)
{
    char* end = nullptr;
    float res = std::strtof(s.c_str(), &end);
    if (std::isnan(res) || !end || end == s.c_str() || end != s.c_str() + s.length()) {
        // invalid or empty argument
        res = defaultVal;
    } else if (res < minVal) {
        res = minVal;
    } else if (res > maxVal) {
        res = maxVal;
    }
    return res;
}

SDL_Surface* ImageFilter::apply(SDL_Surface *surf) const
{
    if (!surf)
        return surf;

    if (isSharedSurface(surf)) {
        // shared surface -> make a copy before modifying in place
        // TODO: skip copy if the filter makes a copy itself
        SDL_Surface* old = surf;
        surf = SDL_DuplicateSurface(old);
        SDL_FreeSurface(old);
        if (!surf) {
            fprintf(stderr, "Could not duplicate surface: %s\n", SDL_GetError());
            return surf;
        }
    }

    if (name == "grey" || name == "gray" || name == "disable") {
        return makeGreyscale(surf, true);
    }
    if (name == "saturation") {
        // arg1: fraction (0..1); default 0.5
        // arg2: colorspace; bt601 = "color-corrected"; all other: AVG(r, g, b)
        float value = 0.5;
        bool mode = false;
        if (!args.empty()) {
            value = tryParseFloat(args[0], 0.5f, 0.f, 255.f);
            if (args.size() > 1)
                mode = strcasecmp(args[1].c_str(), "bt601") == 0 || strcasecmp(args[1].c_str(), "bt.601") == 0;
        }
        if (mode)
            return setSaturation<BWMode::Luminosity>(surf, value);
        return setSaturation<BWMode::Average>(surf, value);
    }
    if (name == "brightness") {
        // arg1: fraction (0..1); default 0.5
        // arg2: colorspace; currently all handled the same
        float value = 0.5;
        if (!args.empty()) {
            value = tryParseFloat(args[0], 0.5f, 0.f, 255.f);
        }
        return setBrightness(surf, value);
    }
    if (name == "greyscale" || name == "grayscale") {
        // same as saturation|0
        // arg1: colorspace; bt601 = "color-corrected"; all other: AVG(r, g, b)
        bool mode = false;
        if (!args.empty())
            mode = strcasecmp(args[0].c_str(), "bt601") == 0 || strcasecmp(args[0].c_str(), "bt.601") == 0;

        if (mode)
            return makeGreyscale<BWMode::Luminosity>(surf, false);
        return makeGreyscale<BWMode::Average>(surf, false);
    }
    if (name == "dim") {
        // same as brightness|0.5
        // arg1: colorspace; currently all handled the same
        return setBrightness(surf, 0.5);
    }
    if (name == "tint" && !args.empty()) {
        // arg1: color string "#rgb", "#rrggbb", "#argb", "#aarrggbb"
        // arg2: image data
        const Widget::Color color = args[0];
        SDL_Surface* mask;
        if (args.size() > 1) {
            mask = IMG_Load_RW(SDL_RWFromMem((void*)args[1].c_str(), (int)args[1].length()), 1);
            if (mask) {
                mask = makeTransparent(mask, 0xff, 0x00, 0xff, false);
                if (mask && mask->format->BitsPerPixel < 32) {
                    // Make sure mask is ARGB as palette images don't work with tint bliting
                    SDL_Surface* old = mask;
                    mask = SDL_ConvertSurfaceFormat(old, SDL_PIXELFORMAT_ARGB8888, 0);
                    SDL_FreeSurface(old);
                }
            }
            if (mask) {
                SDL_SetSurfaceColorMod(mask, color.r,color.g,color.b);
            } else {
                fprintf(stderr, "IMG_Load: %s\n", IMG_GetError());
                return surf;
            }
        } else {
            mask = SDL_CreateRGBSurfaceWithFormat(0, surf->w, surf->h, surf->format->BitsPerPixel, surf->format->format);
            if (mask) {
                SDL_FillRect(mask, nullptr, SDL_MapRGBA(mask->format, color.r,color.g,color.b, SDL_ALPHA_OPAQUE));
            } else {
                fprintf(stderr, "Could not create tint surface: %s\n", SDL_GetError());
                return surf;
            }
        }
        if (mask) {
            SDL_SetSurfaceBlendMode(mask, SDL_BLENDMODE_MUL);

            if ( SDL_BlitSurface(mask, nullptr, surf, nullptr) != 0) {
                fprintf(stderr, "Could not blit surface: %s\n", SDL_GetError());
            }
            SDL_FreeSurface(mask);
        }
        return surf;
    }
    if (name == "overlay" && !args.empty()) {
        // arg1: image data
        auto overlay = IMG_Load_RW(SDL_RWFromMem((void*)args[0].c_str(), (int)args[0].length()), 1);
        if (overlay) {
            overlay = makeTransparent(overlay, 0xff, 0x00, 0xff, false);
        }
        if (overlay) {
            bool first = true;
            for (const auto& arg: args) {
                if (first) {
                    first = false; // skip the first arg (the image)
                } else {
                    std::string tName;
                    std::vector<std::string> tArgs;
                    size_t p = arg.find(':');
                    if (p == std::string::npos) {
                        tName = arg;
                    } else {
                        tName = arg.substr(0,p);
                        while (true) {
                            auto q = arg.find(':', p+1);
                            if (q == std::string::npos) {
                                tArgs.push_back(arg.substr(p+1));
                                break;
                            }
                            tArgs.push_back(arg.substr(p+1, q-p-1));
                            p = q;
                        }
                    }
                    // if overlay has a tint, we need an RGB(A) surface
                    if (tName == "tint" && overlay->format->BitsPerPixel < 32) {
                        SDL_Surface* old = overlay;
                        overlay = SDL_ConvertSurfaceFormat(old, SDL_PIXELFORMAT_ARGB8888, 0);
                        SDL_FreeSurface(old);
                    }
                    overlay = ImageFilter(tName, tArgs).apply(overlay);
                }
            }
            if ( SDL_BlitSurface(overlay, nullptr, surf, nullptr) != 0) {
                fprintf(stderr, "Could not blit surface: %s\n", SDL_GetError());
            }
            SDL_FreeSurface(overlay);
        }
        else {
            fprintf(stderr, "IMG_Load: %s\n", IMG_GetError());
        }
    }

    return surf;
}

} // namespace
