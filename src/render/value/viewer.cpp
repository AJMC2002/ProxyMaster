//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <render/value/viewer.hpp>
#include <render/card/viewer.hpp>

// ----------------------------------------------------------------------------- : ValueViewer

ValueViewer::ValueViewer(DataViewer& parent, const StyleP& style)
  : StyleListener(style), parent(parent)
  , bounding_box(style->getExternalRect())
{}

Package& ValueViewer::getStylePackage() const { return parent.getStylePackage(); }
Package& ValueViewer::getLocalPackage() const { return parent.getLocalPackage(); }

void ValueViewer::setValue(const ValueP& value) {
  assert(value->fieldP == styleP->fieldP); // matching field
  if (valueP == value) return;
  valueP = value;
  onValueChange();
}

bool ValueViewer::containsPoint(const RealPoint& p) const {
  if (nativeLook()) {
    // the box around the value is also part of it
    const double pad = NATIVE_BOX_PADDING;
    return p.x >= -pad && p.y >= -pad && p.x < bounding_box.width + pad && p.y < bounding_box.height + pad;
  }
  return getMask().isOpaque(p, bounding_box.size());
}
RealRect ValueViewer::boundingBoxBorder() const {
  return bounding_box.grow(nativeLook() ? NATIVE_BOX_PADDING + 1 : 5); // the border of the field under the mouse is wider
}
bool ValueViewer::isVisible() const {
  return !hidden
    && getStyle()->visible
    && bounding_box.width > 0
    && bounding_box.height > 0
    && fabs(bounding_box.x) < 100000
    && fabs(bounding_box.y) < 100000;
}

Rotation ValueViewer::getRotation() const {
  return Rotation(deg_to_rad(getStyle()->angle), bounding_box, 1.0, getStretch());
}

#if defined(__WXMSW__)
  // on windows, wxDOT is not actually dotted, so use a custom style to achieve that
  static wxDash dashes_dotted[] = { 0,2 };
  wxPen dotted_pen(wxColour const& color) {
    wxPen pen(color, 1, wxPENSTYLE_USER_DASH);
    pen.SetDashes(2, dashes_dotted);
    return pen;
  }
#else
  wxPen dotted_pen(wxColour const& color) {
    return wxPen(color, 1, wxPENSTYLE_DOT);
  }
#endif

bool ValueViewer::setFieldBorderPen(RotatedDC& dc) {
  if (!getField()->editable) return false;
  DrawWhat what = drawWhat();
  if (!(what & DRAW_BORDERS)) return false;
  if (what & DRAW_ACTIVE) {
    dc.SetPen(wxPen(Color(0, 128, 255), 1, wxPENSTYLE_SOLID));
  } else {
    dc.SetPen(dotted_pen(nativeLook() ? Color(128, 128, 128) : Color(255, 255, 255)));
  }
  return true;
}

void ValueViewer::drawFieldBorder(RotatedDC& dc) {
  if (!setFieldBorderPen(dc)) return;
  dc.SetBrush(*wxTRANSPARENT_BRUSH);
  if (!nativeLook() && !(drawWhat() & DRAW_ACTIVE)) {
    // white dots on a dark line can be seen on every background
    dc.SetPen(wxPen(Color(0, 0, 0, 110), 1));
    drawOutline(dc);
    setFieldBorderPen(dc);
  }
  drawOutline(dc);
}

void ValueViewer::drawHoverBorder(RotatedDC& dc) {
  if (!getField()->editable || !(drawWhat() & DRAW_BORDERS)) return;
  dc.SetBrush(*wxTRANSPARENT_BRUSH);
  dc.SetPen(wxPen(Color(255, 255, 255), 4));
  drawOutline(dc);
  dc.SetPen(wxPen(Color(0, 110, 230), 2));
  drawOutline(dc);
}

void ValueViewer::drawOutline(RotatedDC& dc) {
  const AlphaMask& alpha_mask = getMask(dc);
  if (alpha_mask.isLoaded()) {
    // from mask
    vector<wxPoint> points;
    alpha_mask.convexHull(points);
    if (points.size() < 3) return;
    FOR_EACH(p, points) p = dc.trPixelNoZoom(RealPoint(p.x, p.y));
    dc.getDC().DrawPolygon((int)points.size(), &points[0]);
  } else {
    // simple rectangle
    dc.DrawRectangle(dc.getInternalRect().grow(dc.trInvS(1)));
  }
}

const AlphaMask& ValueViewer::getMask(int w, int h) const {
  GeneratedImage::Options opts(w, h, &getStylePackage(), &getLocalPackage());
  return styleP->mask.get(opts);
}
const AlphaMask& ValueViewer::getMask(const Rotation& rot) const {
  return getMask((int)rot.trX(styleP->width), (int)rot.trY(styleP->height));
}

Context& ValueViewer::getContext() const {
  return parent.getContext();
}

void ValueViewer::redraw() {
  parent.redraw(*this);
}

bool ValueViewer::nativeLook() const {
  return parent.nativeLook();
}
DrawWhat ValueViewer::drawWhat() const {
  return parent.drawWhat(this);
}
bool ValueViewer::isCurrent() const {
  return parent.viewerIsCurrent(this);
}

void ValueViewer::onStyleChange(int changes) {
  if (!(changes & CHANGE_ALREADY_PREPARED)) {
    parent.redraw(*this);
  }
  // update bounding box
  if (!nativeLook()) bounding_box = getStyle()->getExternalRect();
}
