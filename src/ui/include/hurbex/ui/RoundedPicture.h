#pragma once
// A picture as the background of an element, cut to the round corners of that element:
//     decorator: rounded-picture("C:/.../soft.tga");
//
// RmlUi's own `image(...)` always draws a plain rectangle: the covers get round corners because
// their files already have them (WicCoverImages). That is not possible for a picture stretched
// behind a wide row, whose corners must stay round whatever its width. Here the shape is the one of
// the element's background (border-radius included); the picture covers it, centred, the way
// `background-size: cover` does on a web page.

namespace hurbex {

// Adds `rounded-picture` to the words the style sheets know. Once, after Rml::Initialise() and
// before the first screen is loaded.
void registerRoundedPicture();

} // namespace hurbex
