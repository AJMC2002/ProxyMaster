//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <functional>

// ----------------------------------------------------------------------------- : Raster operations

/// Draw on a dc, combining the result with what is already there using a bitwise operation: wxAND, wxOR or wxXOR.
/** Only the Windows version of wxWidgets implements these operations.
 *  With GTK and macOS wxAND draws nothing at all, and wxXOR works on the alpha channel instead of on the color.
 *  There the drawing is done on a temporary dc, and the pixels are combined by hand.
 *
 *  'draw' should only draw, it should not change the logical function of the dc it is given.
 *  It has to set the pen and brush it uses, and the things it draws should not overlap,
 *  because on Windows the operation is done for each of them, and elsewhere only once.
 */
void draw_with_raster_op(DC& dc, wxRasterOperationMode op, const std::function<void(DC&)>& draw);
