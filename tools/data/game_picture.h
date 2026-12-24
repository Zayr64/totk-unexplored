#pragma once

// Pictures of the game (BNTX files, decompressed) in ASTC or BC4, as pixels, for the generators of this folder.
//
// The graphics driver decodes them: with Mesa, LIBGL_ALWAYS_SOFTWARE=1 does it without a GPU. How the files are laid
// out: Hyrule Progress (coenraadhuman, MIT).
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace GamePicture
{
    [[noreturn]] inline void Fail(const std::string& what)
    {
        std::fprintf(stderr, "%s\n", what.c_str());
        std::exit(1);
    }

    struct Blocks
    {
        int width = 0, height = 0; // in pixels
        GLenum format = 0;
        std::vector<uint8_t> data; // row by row
    };

    inline uint32_t U32(const std::vector<uint8_t>& d, size_t at)
    {
        if (at + 4 > d.size())
            Fail("a texture cut short");
        return d[at] | d[at + 1] << 8 | d[at + 2] << 16 | static_cast<uint32_t>(d[at + 3]) << 24;
    }

    // The texture of this name in the file, or the first one, its blocks out of the order the console's GPU keeps them in
    inline Blocks Read(const std::string& path, const std::string& name = std::string())
    {
        std::ifstream file(path, std::ios::binary);
        const std::vector<uint8_t> d((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        const char mark[] = {'B', 'R', 'T', 'I'};
        const auto find = [&](size_t from) { return static_cast<size_t>(std::search(d.begin() + from, d.end(), mark, mark + 4) - d.begin()); };
        const auto named = [&](size_t at) {
            const size_t text = U32(d, at + 0x60) + 2; // after its length
            return text + name.size() < d.size() && d[text + name.size()] == 0 && std::equal(name.begin(), name.end(), d.begin() + text);
        };
        size_t i = find(0);
        while (!name.empty() && i + 0x78 <= d.size() && !named(i))
            i = find(i + 4);
        const uint32_t kind = i + 0x78 > d.size() ? 0 : U32(d, i + 0x1C) >> 8;
        if (kind != 0x1D && kind != 0x2D && kind != 0x34 && kind != 0x3A)
            Fail("not a picture in BC4 or in ASTC of 4 x 4, 8 x 8 or 12 x 12: " + path + " " + name);
        const int block = kind == 0x34 ? 8 : kind == 0x3A ? 12 : 4;
        Blocks out;
        out.format = kind == 0x1D ? GL_COMPRESSED_RED_RGTC1 : kind == 0x2D ? GL_COMPRESSED_RGBA_ASTC_4x4_KHR : kind == 0x34 ? GL_COMPRESSED_RGBA_ASTC_8x8_KHR : GL_COMPRESSED_RGBA_ASTC_12x12_KHR;
        out.width = static_cast<int>(U32(d, i + 0x24));
        out.height = static_cast<int>(U32(d, i + 0x28));
        const size_t Bytes = kind == 0x1D ? 8 : 16;
        const size_t data = U32(d, U32(d, i + 0x70)), gobRows = size_t(1) << (U32(d, i + 0x34) & 7);
        const size_t rowBytes = (out.width + block - 1) / block * Bytes, rows = (out.height + block - 1) / block, gobsWide = (rowBytes + 63) / 64;
        out.data.resize(rowBytes * rows);
        for (size_t y = 0; y < rows; ++y)
            for (size_t x = 0; x < rowBytes; x += Bytes)
            {
                const size_t from = data + (y / (8 * gobRows) * gobsWide + x / 64) * 512 * gobRows + y % (8 * gobRows) / 8 * 512 +
                                    x % 64 / 32 * 256 + y % 8 / 2 * 64 + x % 32 / 16 * 32 + y % 2 * 16 + x % 16;
                if (from + Bytes > d.size())
                    Fail("a texture cut short: " + path);
                std::memcpy(&out.data[y * rowBytes + x], &d[from], Bytes);
            }
        return out;
    }

    inline void OpenDriver()
    {
        const auto display = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
        const EGLDisplay egl = display ? display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr) : EGL_NO_DISPLAY;
        const EGLint wanted[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE};
        EGLConfig config = nullptr;
        EGLint count = 0;
        if (!eglInitialize(egl, nullptr, nullptr) || !eglBindAPI(EGL_OPENGL_API) || !eglChooseConfig(egl, wanted, &config, 1, &count) ||
            !eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, eglCreateContext(egl, count ? config : nullptr, EGL_NO_CONTEXT, nullptr)))
            Fail("no graphics driver");
        const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
        if (extensions == nullptr || std::strstr(extensions, "GL_KHR_texture_compression_astc_ldr") == nullptr)
            Fail("the graphics driver does not read ASTC");
    }

    // 4 bytes a pixel, the top row first
    inline std::vector<uint8_t> Decode(const Blocks& blocks)
    {
        static const auto upload = reinterpret_cast<PFNGLCOMPRESSEDTEXIMAGE2DPROC>(eglGetProcAddress("glCompressedTexImage2D"));
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        upload(GL_TEXTURE_2D, 0, blocks.format, blocks.width, blocks.height, 0, static_cast<GLsizei>(blocks.data.size()), blocks.data.data());
        std::vector<uint8_t> rgba(static_cast<size_t>(blocks.width) * blocks.height * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        if (glGetError() != GL_NO_ERROR)
            Fail("the graphics driver could not read a picture");
        // One channel: how opaque a white picture is
        for (size_t p = 0; blocks.format == GL_COMPRESSED_RED_RGTC1 && p < rgba.size(); p += 4)
        {
            rgba[p + 3] = rgba[p];
            rgba[p] = rgba[p + 1] = rgba[p + 2] = 255;
        }
        glDeleteTextures(1, &texture);
        return rgba;
    }
}
