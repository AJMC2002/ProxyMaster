//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/raster_op.hpp>

// ----------------------------------------------------------------------------- : Raster operations

void draw_with_raster_op(DC& dc, wxRasterOperationMode op, const std::function<void(DC&)>& draw) {
#ifdef __WXMSW__
  dc.SetLogicalFunction(op);
  draw(dc);
  dc.SetLogicalFunction(wxCOPY);
#else
  wxASSERT(op == wxAND || op == wxOR || op == wxXOR);
  wxSize size = dc.GetSize();
  if (size.GetWidth() <= 0 || size.GetHeight() <= 0) return;
  // what is there now
  Bitmap dst_bmp(size.GetWidth(), size.GetHeight(), 24);
  {
    wxMemoryDC dst_dc(dst_bmp);
    dst_dc.Blit(0, 0, size.GetWidth(), size.GetHeight(), &dc, 0, 0, wxCOPY);
  }
  // what to combine it with, starting from the color that changes nothing
  Bitmap src_bmp(size.GetWidth(), size.GetHeight(), 24);
  {
    wxMemoryDC src_dc(src_bmp);
    src_dc.SetBackground(op == wxAND ? *wxWHITE_BRUSH : *wxBLACK_BRUSH);
    src_dc.Clear();
    draw(src_dc);
  }
  // combine
  Image dst = dst_bmp.ConvertToImage();
  Image src = src_bmp.ConvertToImage();
  Byte* dst_data = dst.GetData();
  const Byte* src_data = src.GetData();
  size_t count = 3 * (size_t)size.GetWidth() * (size_t)size.GetHeight();
  if (op == wxAND) {
    for (size_t i = 0; i < count; ++i) dst_data[i] &= src_data[i];
  } else if (op == wxOR) {
    for (size_t i = 0; i < count; ++i) dst_data[i] |= src_data[i];
  } else {
    for (size_t i = 0; i < count; ++i) dst_data[i] ^= src_data[i];
  }
  dc.DrawBitmap(Bitmap(dst), 0, 0, false);
#endif
}
