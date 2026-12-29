// SPDX-License-Identifier: GPL-3.0-or-later
// The args of the asset events: WMO buffers and textures.
// The core raises none of them here (Events.def says what there is in their place).

#pragma once

#include <cstdint>

namespace wxl::events
{
    /// OnWmoRootLoad: the root buffer, to reshape in place.
    struct WmoRootLoadArgs { void* root; };

    /// OnWmoGroupLoad: the group buffer, to reshape in place.
    struct WmoGroupLoadArgs { void* group; };

    /// OnTextureUpload: a texture about to upload.
    struct TextureUploadArgs { void* texture; uint32_t width; uint32_t height; };

    /// OnBlpLoad, read-only: `name` is the virtual path asked for (compare case-insensitively),
    /// `handle` null on failure.
    struct BlpLoadArgs { const char* name; void* handle; };
}
