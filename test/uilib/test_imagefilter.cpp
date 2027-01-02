#include <cassert>
#include <vector>
#include <gtest/gtest.h>
#include <SDL2/SDL.h>
#include "../../src/core/assets.h"
#include "../../src/core/fileutil.h"
#include "../../src/uilib/imagefilter.h"


using namespace Ui;

#define ALL_KNOWN_FILTERS \
"grey", \
"gray", \
"disable", \
"saturation", \
"greyscale", \
"grayscale", \
"brightness", \
"dim", \
"overlay"

class ImageFilterSuite : public testing::TestWithParam<std::string_view>
{
};

static std::string getSampleOverlayData()
{
    static std::string res;
    if (res.empty()) {
        [[maybe_unused]]
        const bool ok = readFile(asset("open.png"), res);
        assert(ok);
    }
    return res;
}

static SDL_Surface* convertToARGB(SDL_Surface* surf) {
    if (surf->format->BitsPerPixel < 32) {
        SDL_Surface *old = surf;
        surf = SDL_ConvertSurfaceFormat(old, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_FreeSurface(old);
    }
    return surf;
}

static std::string getPaletteData(const SDL_Surface* surf)
{
    if (surf->format->palette) {
        return {reinterpret_cast<const char *>(surf->format->palette->colors), sizeof(SDL_Color) * surf->format->palette->ncolors};
    }
    return {};
}

static std::string getPixelData(const SDL_Surface* surf)
{
    if (surf->pixels) {
        assert(surf->h > 0 && surf->pitch > 0);
        return {static_cast<const char *>(surf->pixels), static_cast<std::string::size_type>(surf->h * surf->pitch)};
    }
    return {};
}

TEST_P(ImageFilterSuite, NullInNullOut) {
    SDL_Surface *surf = nullptr;
    const ImageFilter filter(std::string{GetParam()}, getSampleOverlayData());
    EXPECT_EQ(surf, filter.apply(surf));
}

TEST_P(ImageFilterSuite, SomethingInOtherOut) {
    SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf);
    const std::string originalData = getPixelData(surf);
    const std::string originalPalette = getPaletteData(surf);
    const ImageFilter filter(std::string{GetParam()}, getSampleOverlayData());
    SDL_Surface* surf2 = filter.apply(surf);
    ASSERT_TRUE(surf2);
    const std::string modifiedData = getPixelData(surf2);
    if (surf2->format->palette) {
        // filter may just change the palette for images with color palette
        const std::string modifiedPalette = getPaletteData(surf2);
        EXPECT_TRUE(originalData != modifiedData || originalPalette != modifiedPalette);
    } else {
        // filter has to modify data if the image has no color palette
        EXPECT_NE(originalData, modifiedData);
    }
    SDL_FreeSurface(surf2);
    if (surf != surf2) {
        // we expected filter to modify the surface in place
        SDL_FreeSurface(surf);
        FAIL() << "Unexpected copy of surf";
    }
}

TEST_P(ImageFilterSuite, MakesCopyIfRequired) {
    SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf);
#ifdef SDL_DONTFREE
    surf->flags |= SDL_DONTFREE;
#else
    surf->refcount = 2;
#endif
    const std::string originalData = getPixelData(surf);
    const std::string originalPalette = getPaletteData(surf);
    const ImageFilter filter(std::string{GetParam()}, getSampleOverlayData());
    SDL_Surface* surf2 = filter.apply(surf);
#ifdef SDL_DONTFREE
    surf->flags &= ~SDL_DONTFREE;
#else
    surf->refcount = 1;
#endif
    SDL_FreeSurface(surf);
    ASSERT_NE(surf, surf2) << "Did not make a copy";
    ASSERT_TRUE(surf2);
    SDL_FreeSurface(surf2);
}

INSTANTIATE_TEST_SUITE_P(
    KnownFilters,
    ImageFilterSuite,
    testing::Values(ALL_KNOWN_FILTERS)
);

TEST(ImageFilterTest, GreyscaleIsSaturation0) {
    auto surf0 = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf0);
    const ImageFilter filter1("greyscale");
    SDL_Surface *surf1 = filter1.apply(surf0);
    ASSERT_TRUE(surf1);
    surf0 = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf0);
    const ImageFilter filter2("saturation", "0");
    SDL_Surface *surf2 = filter2.apply(surf0);
    ASSERT_TRUE(surf2);
    const std::string data1 = getPixelData(surf1);
    const std::string data2 = getPixelData(surf2);
    EXPECT_EQ(data1, data2);
    if (surf1->format->palette) {
        ASSERT_TRUE(surf2->format->palette);
        EXPECT_EQ(getPaletteData(surf1), getPaletteData(surf2));
    } else {
        EXPECT_FALSE(surf2->format->palette);
    }
    SDL_FreeSurface(surf1);
    SDL_FreeSurface(surf2);
}

TEST(ImageFilterTest, DimIsHalfBrightness) {
    auto surf0 = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf0);
    const ImageFilter filter1("dim");
    SDL_Surface *surf1 = filter1.apply(surf0);
    ASSERT_TRUE(surf1);
    surf0 = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf0);
    const ImageFilter filter2("brightness", "0.5");
    SDL_Surface *surf2 = filter2.apply(surf0);
    ASSERT_TRUE(surf2);
    const std::string data1 = getPixelData(surf1);
    const std::string data2 = getPixelData(surf2);
    EXPECT_EQ(data1, data2);
    if (surf1->format->palette) {
        ASSERT_TRUE(surf2->format->palette);
        EXPECT_EQ(getPaletteData(surf1), getPaletteData(surf2));
    } else {
        EXPECT_FALSE(surf2->format->palette);
    }
    SDL_FreeSurface(surf1);
    SDL_FreeSurface(surf2);
}

TEST(ImageFilterTest, BT601IsNotDefault) {
    auto surf0 = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf0);
    std::vector<std::string> args{"0", "bt601"};
    const ImageFilter filter1("saturation", args);
    SDL_Surface *surf1 = filter1.apply(surf0);
    ASSERT_TRUE(surf1);
    surf0 = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf0);
    const ImageFilter filter2("saturation", "0");
    SDL_Surface *surf2 = filter2.apply(surf0);
    ASSERT_TRUE(surf2);
    const std::string data1 = getPixelData(surf1);
    const std::string data2 = getPixelData(surf2);
    if (data1 == data2) {
        ASSERT_TRUE(surf1->format->palette);
        ASSERT_TRUE(surf2->format->palette);
        EXPECT_NE(getPaletteData(surf1), getPaletteData(surf2));
    }
    SDL_FreeSurface(surf1);
    SDL_FreeSurface(surf2);
}

TEST(ImageFilterTest, UnknownFilterUnmodified) {
    SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf);
    const std::string originalData = getPixelData(surf);
    const std::string originalPalette = getPaletteData(surf);
    const ImageFilter filter("unknown", getSampleOverlayData());
    SDL_Surface* surf2 = filter.apply(surf);
    ASSERT_TRUE(surf2);
    EXPECT_EQ(surf, surf2);
    const std::string modifiedData = getPixelData(surf2);
    const std::string modifiedPalette = getPaletteData(surf2);
    EXPECT_EQ(originalData, modifiedData);
    EXPECT_EQ(originalPalette, modifiedPalette);
    SDL_FreeSurface(surf2);
    if (surf != surf2) {
        // we expected filter to modify the surface in place
        SDL_FreeSurface(surf);
        FAIL() << "Unexpected copy of surf";
    }
}

TEST(ImageFilterTest, MissingOverlayUnmodied) {
    SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
    ASSERT_TRUE(surf);
    const std::string originalData = getPixelData(surf);
    const std::string originalPalette = getPaletteData(surf);
    const ImageFilter filter("overlay", "");
    SDL_Surface* surf2 = filter.apply(surf);
    ASSERT_TRUE(surf2);
    EXPECT_EQ(surf, surf2);
    const std::string modifiedData = getPixelData(surf2);
    const std::string modifiedPalette = getPaletteData(surf2);
    EXPECT_EQ(originalData, modifiedData);
    EXPECT_EQ(originalPalette, modifiedPalette);
    SDL_FreeSurface(surf2);
    if (surf != surf2) {
        // we expected filter to modify the surface in place
        SDL_FreeSurface(surf);
        FAIL() << "Unexpected copy of surf";
    }
}

TEST(ImageFilterTest, MissingTintUnmodied) {
    SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
    ASSERT_TRUE(surf);
    const std::string originalData = getPixelData(surf);
    const std::string originalPalette = getPaletteData(surf);
    const ImageFilter filter("tint");
    SDL_Surface* surf2 = filter.apply(surf);
    ASSERT_TRUE(surf2);
    EXPECT_EQ(surf, surf2);
    const std::string modifiedData = getPixelData(surf2);
    const std::string modifiedPalette = getPaletteData(surf2);
    EXPECT_EQ(originalData, modifiedData);
    EXPECT_EQ(originalPalette, modifiedPalette);
    SDL_FreeSurface(surf2);
    if (surf != surf2) {
        // we expected filter to modify the surface in place
        SDL_FreeSurface(surf);
        FAIL() << "Unexpected copy of surf";
    }
}

TEST(ImageFilterTest, NoTintUnmodied) {
    SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
    ASSERT_TRUE(surf);
    const std::string originalData = getPixelData(surf);
    const std::string originalPalette = getPaletteData(surf);
    const ImageFilter filter("tint", "#FFFFFF");
    SDL_Surface* surf2 = filter.apply(surf);
    ASSERT_TRUE(surf2);
    EXPECT_EQ(surf, surf2);
    const std::string modifiedData = getPixelData(surf2);
    const std::string modifiedPalette = getPaletteData(surf2);
    EXPECT_EQ(originalData, modifiedData);
    EXPECT_EQ(originalPalette, modifiedPalette);
    SDL_FreeSurface(surf2);
    if (surf != surf2) {
        // we expected filter to modify the surface in place
        SDL_FreeSurface(surf);
        FAIL() << "Unexpected copy of surf";
    }
}

TEST(ImageFilterTest, TintSupportsShortHexColor) {
    std::string originalData;
    std::string originalPalette;
    std::string data1;
    std::string palette1;
    std::string data2;
    std::string palette2;
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        originalData = getPixelData(surf);
        originalPalette = getPaletteData(surf);
        ImageFilter filter("tint", "#FF0000");
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data1 = getPixelData(surf2);
        palette1 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        ImageFilter filter("tint", "#F00");
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data2 = getPixelData(surf2);
        palette2 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    ASSERT_TRUE(originalData != data1 || originalPalette != palette1) << "Tint didn't modify image";
    ASSERT_TRUE(data1 == data2 && palette1 == palette2) << "Tint didn't read hex color correctly";
}

TEST(ImageFilterTest, FilteredTint) {
    std::string originalData;
    std::string originalPalette;
    std::string data1;
    std::string palette1;
    std::string data2;
    std::string palette2;
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        originalData = getPixelData(surf);
        originalPalette = getPaletteData(surf);
        ImageFilter filter("tint", "#FF0000");
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data1 = getPixelData(surf2);
        palette1 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        std::vector<std::string> args = {"#FF0000", getSampleOverlayData()};
        ImageFilter filter("tint", args);
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data2 = getPixelData(surf2);
        palette2 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    ASSERT_TRUE(originalData != data1 || originalPalette != palette1) << "Tint didn't modify image";
    ASSERT_TRUE(originalData != data2 || originalData != palette2) << "Tint didn't modify image";
    ASSERT_TRUE(data1 != data2 || palette1 != palette2) << "Tint mask wasn't used";
}

TEST(ImageFilterTest, FilteredOverlay) {
    std::string data0;
    std::string palette0;
    std::string data1;
    std::string palette1;
    std::string data2;
    std::string palette2;
    {
        SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
        ASSERT_TRUE(surf);
        ImageFilter filter("overlay", getSampleOverlayData());
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data1 = getPixelData(surf2);
        palette1 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
        ASSERT_TRUE(surf);
        data0 = getPixelData(surf);
        palette0 = getPaletteData(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "grey"};
        ImageFilter filter("overlay", args);
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data2 = getPixelData(surf2);
        palette2 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    ASSERT_TRUE(data0 != data2 || palette0 != palette2);
    ASSERT_TRUE(data1 != data2 || palette1 != palette2);
}

TEST(ImageFilterTest, OverlayFilterArguments) {
    std::string data0;
    std::string palette0;
    std::string data1;
    std::string palette1;
    std::string data2;
    std::string palette2;
    std::string data3;
    std::string palette3;
    std::string data4;
    std::string palette4;
    {
        SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
        ASSERT_TRUE(surf);
        data0 = getPixelData(surf);
        palette0 = getPaletteData(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "saturation"};
        ImageFilter filter("overlay", args);
        SDL_Surface* surf1 = filter.apply(surf);
        ASSERT_TRUE(surf1);
        data1 = getPixelData(surf1);
        palette1 = getPaletteData(surf1);
        SDL_FreeSurface(surf1);
        if (surf != surf1) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf1) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
        ASSERT_TRUE(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "saturation:0"};
        ImageFilter filter("overlay", args);
        SDL_Surface* surf1 = filter.apply(surf);
        ASSERT_TRUE(surf1);
        data2 = getPixelData(surf1);
        palette2 = getPaletteData(surf1);
        SDL_FreeSurface(surf1);
        if (surf != surf1) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf1) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
        ASSERT_TRUE(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "dim", "greyscale"};
        ImageFilter filter("overlay", args);
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data3 = getPixelData(surf2);
        palette3 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = IMG_Load(asset("closed.png").u8string().c_str());
        ASSERT_TRUE(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "brightness:0.5", "saturation:0"};
        ImageFilter filter("overlay", args);
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data4 = getPixelData(surf2);
        palette4 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    ASSERT_TRUE(data1 != data0 || palette1 != palette0);
    ASSERT_TRUE(data2 != data0 || palette2 != palette0);
    ASSERT_TRUE(data2 != data1 || palette2 != palette1);
    ASSERT_TRUE(data3 == data4 && palette3 == palette4);
}

TEST(ImageFilterTest, OverlayTint) {
    // Image + Overlay
    std::string originalPixel;
    std::string originalPalette;
    // Tint Image + Overlay
    std::string data1;
    std::string palette1;
    // Image + Tint Overlay
    std::string data2;
    std::string palette2;
    // Tint Image + Tint Overlay
    std::string data3;
    std::string palette3;
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        ImageFilter filter("overlay", getSampleOverlayData());
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        originalPixel = getPixelData(surf2);
        originalPalette = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        ImageFilter filter("tint", "#FF0000");
        surf = filter.apply(surf);
        ImageFilter filter2("overlay", getSampleOverlayData());
        SDL_Surface* surf2 = filter2.apply(surf);
        ASSERT_TRUE(surf2);
        data1 = getPixelData(surf2);
        palette1 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "tint:#FF0000"};
        ImageFilter filter("overlay", args);
        SDL_Surface* surf2 = filter.apply(surf);
        ASSERT_TRUE(surf2);
        data2 = getPixelData(surf2);
        palette2 = getPaletteData(surf2);
        SDL_FreeSurface(surf2);
        if (surf != surf2) // we expected filter to modify the surface in place
            SDL_FreeSurface(surf);
        EXPECT_EQ(surf, surf2) << "Unexpected copy of surf";
    }
    {
        SDL_Surface* surf = convertToARGB(IMG_Load(asset("closed.png").u8string().c_str()));
        ASSERT_TRUE(surf);
        ImageFilter filter("tint", "#FF0000");
        surf = filter.apply(surf);
        std::vector<std::string> args = {getSampleOverlayData(), "tint:#FF0000"};
        ImageFilter filter2("overlay", args);
        SDL_Surface* surf2 = filter2.apply(surf);
        ASSERT_TRUE(surf2);
        data3 = getPixelData(surf2);
        palette3 = getPaletteData(surf2);
    }
    ASSERT_TRUE(originalPixel != data1 || originalPalette != palette1) << "Tint wasn't applied to image";
    ASSERT_TRUE(originalPixel != data2 || originalPalette != palette2) << "Tint wasn't applied to image";
    ASSERT_TRUE(originalPixel != data3 || originalPalette != palette3) << "Tint wasn't applied to image";
    ASSERT_TRUE(data1 != data2 || palette1 != palette2) << "Tint was applied to wrong part of image";
    ASSERT_TRUE(data1 != data3 || palette1 != palette3) << "Tint was applied to wrong part of image";
    ASSERT_TRUE(data2 != data3 || palette2 != palette3) << "Tint was applied to wrong part of image";
}

TEST(ImageFilterTest, CompareArgless) {
    EXPECT_EQ(ImageFilter{"test"}, ImageFilter{"test"});
    EXPECT_FALSE(ImageFilter{"test1"} == ImageFilter{"test2"});
}

TEST(ImageFilterTest, CompareSimpleArg) {
    EXPECT_EQ((ImageFilter{"test", "arg"}), (ImageFilter{"test", "arg"}));
    EXPECT_FALSE((ImageFilter{"test", "arg1"} == ImageFilter{"test", "arg2"}));
}

TEST(ImageFilterTest, CompareArgVector) {
    std::vector<std::string> args1 = {"arg1", "arg2"};
    std::vector<std::string> args2 = {"arg1", "arg2"};
    std::vector<std::string> args3 = {"arg1", "arg2", "arg3"};
    const ImageFilter filter("test", args1);
    const ImageFilter same("test", args2);
    const ImageFilter other("test", args3);
    EXPECT_EQ(filter, same);
    EXPECT_FALSE(filter == other);
}
