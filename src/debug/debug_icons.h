#pragma once

#include "tr/tr_texture.h"

namespace debug {

    tr::texture_atlas_ptr GetDebugIconTextureAtlas();
    void ResetDebugIconTextureAtlas();

} // namespace debug