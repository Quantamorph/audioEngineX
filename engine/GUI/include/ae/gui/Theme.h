#pragma once

// audioEngine GUI runtime - theme.
//
// Theme is a small palette of colors + metrics shared by controls so the whole
// UI can be restyled consistently (including AI-recolored variants). Plain
// value type; copy freely. UI-thread only.

#include <ae/gfx/Geometry.h>

namespace ae::gui {

struct Theme {
	gfx::Color background = gfx::Color::Rgb(24, 24, 28);
	gfx::Color panel = gfx::Color::Rgb(36, 36, 42);
	gfx::Color track = gfx::Color::Rgb(58, 58, 66);
	gfx::Color fill = gfx::Color::Rgb(220, 140, 40);
	gfx::Color knob = gfx::Color::Rgb(200, 200, 210);
	gfx::Color text = gfx::Color::Rgb(235, 235, 240);
	gfx::Color accent = gfx::Color::Rgb(80, 160, 255);

	f32 fontSize = 12.0f;
	f32 cornerRadius = 4.0f;
};

} // namespace ae::gui