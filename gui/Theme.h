#pragma once

class QWidget;

// Light and dark mode, painted as a whole look rather than a bare palette:
// a dark charcoal window, a slightly lighter bar across the top, dashed drop
// zones, cards with a hairline border and one blue accent for the action that
// matters on each screen.
//
// The message colours live here too: four uses only (default text, green for a
// finished task, amber for something unusual, red for a failure). Colour that
// appears everywhere stops meaning anything.
namespace Theme {

enum class Mode { Light, Dark };

// A label's mood. The colour itself is chosen by the active stylesheet, so a
// tone set in the dark palette turns the right shade of green when the window
// switches to the light one. No hex value is written on the widget.
enum class Tone { None, Good, Warn, Error };

Mode load();
void save(Mode mode);

// Sets the Fusion style, the palette and the application stylesheet.
void apply(Mode mode);

// Tags a label with a tone; the stylesheet does the colouring.
void setTone(QWidget* widget, Tone tone);

}  // namespace Theme
