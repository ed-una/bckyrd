/**
 ******************************************************************************
 * @file    Gallery.hpp
 * @brief   The design gallery (build with BCKYRD_DESIGN_GALLERY): every screen
 *          in every state, with fixed sample values, one page at a time.
 *
 * L1 and L2 step to the previous and next page, R2 and R1 jump ten back
 * and ten on. The gallery takes every button, so no page can leave it.
 * Only for reviewing the design: a runner never sees it.
 ******************************************************************************
 */

#ifndef GALLERY_HPP
#define GALLERY_HPP

#include <cstdint>

#include "gui/gallery/GalleryPages.hpp"

class Model;
class Screen;

namespace Gallery
{

enum class Page : uint16_t {
#define BCKYRD_GALLERY_ENUM(id, name) id,
    BCKYRD_GALLERY_PAGES(BCKYRD_GALLERY_ENUM)
#undef BCKYRD_GALLERY_ENUM
    Count
};

/// Fill the model with the current page's samples and build its screen.
Screen* make(Model& model);

/// A button code while the gallery runs. True if the gallery took it (it
/// takes them all); a step goes to the new page on the next frame.
bool handleKey(uint8_t code);

/// The current page's file name ("run-A").
const char* pageName();

} // namespace Gallery

#endif // GALLERY_HPP
