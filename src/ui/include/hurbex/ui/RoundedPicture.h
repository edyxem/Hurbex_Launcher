#pragma once
// A picture as the background of an element, cut to the round corners of that element:
//     decorator: rounded-picture("C:/.../soft.tga");
//
// RmlUi's own `image(...)` always draws a plain rectangle: its edges look like stairs as soon as the
// card leans (the carousel), and its corners are square. Here the shape is the one of the element's
// background (border-radius included), so its edges are smoothed like those of any other shape
// (SmoothEdges.h); the picture covers it, centred, the way `background-size: cover` does on a web page.
// Used for every cover, photo and blurred background of a row (GameColor.h, FriendsFormat.h).

namespace hurbex {

// Adds `rounded-picture` to the words the style sheets know. Once, after Rml::Initialise() and
// before the first screen is loaded.
void registerRoundedPicture();

} // namespace hurbex
