//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

/** @file gui/util.hpp
 *  Utility functions for use in the gui. Most are related to drawing.
 */
 
// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

class RotatedDC;
class RealRect;

// ----------------------------------------------------------------------------- : Window related

/// Id of the control that has the focus in the given window, or -1 if no control has the focus
int focused_control(const Window* window);

/// (Try to) set the status text of a parent of window
void set_status_text(Window* window, const String& text);

/// Set the help text for a window, it will be shown in the status bar on mouse over
void set_help_text(Window* window, const String& text);

// ----------------------------------------------------------------------------- : DC related

/// Fill a DC with a single color
void clearDC(DC& dc, const wxBrush& brush);

/// Fill a newly allocated DC with black, if the platform doesn't do so automaticly
void clearDC_black(DC& dc);

/// Draw a checkerboard pattern
/** dark: use colors for a dark theme, on which both black and white pictures can be seen */
void draw_checker(RotatedDC& dc, const RealRect&, bool dark = false);

/// Color for text drawn on top of a checkerboard pattern
Color checker_text_color(bool dark);

// ----------------------------------------------------------------------------- : Image related

/// Proxy around Image.LoadFile that suppresses errors. 
bool image_load_file(Image& image, wxInputStream &stream);

/// Proxy around Image.LoadFile that suppresses errors. 
bool image_load_file(Image& image, const wxString &name);

/// The types of pictures that can be opened, for use in a file dialog
String image_file_types();

// ----------------------------------------------------------------------------- : Tool/menu bar

/// Generate an image to use for the disabled state of menu and toolbar items
Image generate_disabled_image(Image const& image);

void set_menu_item_image(wxMenuItem* item, const String& resource);

// menu items with images.
// resource may be nullptr
wxMenuItem* make_menu_item(wxMenu*, int id, const char* resource, const String& text, const String& help, wxItemKind kind = wxITEM_NORMAL, wxMenu* submenu = nullptr);
wxMenuItem* make_menu_item_tr(wxMenu*, int id, const char* resource, const String& locale_key, wxItemKind kind = wxITEM_NORMAL, wxMenu* submenu = nullptr);
wxMenuItem* add_menu_item(wxMenu*, int id, const char* resource, const String& text, const String& help, wxItemKind kind = wxITEM_NORMAL, wxMenu* submenu = nullptr);
wxMenuItem* add_menu_item_tr(wxMenu*, int id, const char* resource, const String& locale_key, wxItemKind kind = wxITEM_NORMAL, wxMenu* submenu = nullptr);

// toolbars with images loaded from resource
// resource may be nullptr
wxToolBarToolBase* add_tool(wxToolBar*, int id, const char* resource, const String& label, const String& tooltip, const String& help, wxItemKind kind = wxITEM_NORMAL, int pos = wxNOT_FOUND);
// add a tool to a toolbar, translate tooltip and help using locale. It is added at the end if pos is wxNOT_FOUND
wxToolBarToolBase* add_tool_tr(wxToolBar*, int id, const char* resource, const String& locale_key, bool label = false, wxItemKind kind = wxITEM_NORMAL, int pos = wxNOT_FOUND);
// remove everything after the first tools
void delete_tools_from(wxToolBar*, size_t first);

// ----------------------------------------------------------------------------- : Resource related

/// Load an image from a resource
/** Icons are svg files, those are drawn in the given size, in the color of normal text or the given color */
Image load_resource_image(const String& name, const wxSize& size = wxSize(16, 16), const wxColour& color = wxNullColour);

/// Load an icon from a resource, it is drawn again when it is shown on a screen with another scale
wxBitmapBundle load_resource_bitmap(const String& name, const wxSize& size);

/// Draw an svg image, as large as possible in the given size. Returns an invalid image if that is not possible
Image svg_to_image(const std::string& svg, const wxSize& size);

/// Load a cursor from a resource
wxCursor load_resource_cursor(const String& name);

/// Load an icon from a resource
wxIcon load_resource_icon(const String& name);

/// The size of the images in the main toolbars, it depends on the size of the text
wxSize tool_image_size();

// ----------------------------------------------------------------------------- : Platform look

/// Find the font that the system uses for normal text, has to be called before making any windows
/** wxWidgets uses the font of buttons, some GTK themes make those bold. */
void init_system_font();

/// Turns off the tooltips in a window while a popup window is open
/** On Wayland there can only be one popup at a time: a list doesn't open when a tooltip is visible,
 *  and a tooltip that wants to appear next to an open list only gives a warning. */
class TooltipBlocker {
public:
  TooltipBlocker() = default;
  TooltipBlocker(const TooltipBlocker&) = delete;
  TooltipBlocker& operator=(const TooltipBlocker&) = delete;
  ~TooltipBlocker() { stop(); }

  /// Hide the tooltip that is visible now, and don't show others in the window that contains this one
  void start(Window* window);
  void stop();
  /// Are there windows without tooltips?
  static bool isActive() { return active > 0; }

private:
  static int active;
  bool started = false;
  vector<void*> widgets; ///< GtkWidgets that should get their tooltip back
};

/// Color of the border around text boxes that we draw ourselves
/** Based on the text color, because in some themes boxes have the same color as the window. */
Color control_border_color();

/// Background color of windows and dialogs
/** wxWidgets gives the color of buttons instead, in some themes those are lighter than the window. */
Color window_background_color();

/// Draws a box for a control *around* a rect
/** Based on wxRendererXP::DrawComboBoxDropButton */
void draw_control_box(Window* win, DC& dc, const wxRect& rect, bool focused, bool enabled = true);

/// Draw a (possibly themed) button
void draw_button(Window* win, DC& dc, const wxRect& rect, bool focused, bool down, bool enabled);

/// Draws an arrow for a menu item indicating it has a sub menu
void draw_menu_arrow(Window* win, DC& dc, const wxRect& rect, bool active);

/// Draws a drop down arrow corresponding to that used by a combo box
void draw_drop_down_arrow(Window* win, DC& dc, const wxRect& rect, bool active);

/// Draws a check box
void draw_checkbox(const Window* win, DC& dc, const wxRect& rect, bool checked, bool enabled = true);

/// Draws a radio button
void draw_radiobox(const Window* win, DC& dc, const wxRect& rect, bool checked, bool enabled = true);

/// Enable fancy themed selection rectangle on windows
void enable_themed_selection_rectangle(Window* win);

