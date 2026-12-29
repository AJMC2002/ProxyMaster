//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/symbol.hpp>

// ----------------------------------------------------------------------------- : Image to symbol

/// Import an image as a symbol.
/** Handles MSE1 symbols by cutting out the symbol rectangle */
SymbolP import_symbol(Image& img);

/// Make a symbol with the shape of a picture.
/** The shape is everything that is not transparent, or that has another color than the corner if nothing is.
 *  The proportions are kept. Returns null if there is no shape in the picture */
SymbolP picture_to_symbol(const Image& img);

/// Remove the transparent space around a picture, and make it smaller if it has more detail than is useful for a symbol
Image trim_symbol_picture(const Image& img);

/// Does the image represent a MSE1 symbol file?
/** Does some heuristic checks */
bool is_mse1_symbol(const Image& img);

/// Convert an image to a symbol, destroys the image in the process
SymbolP image_to_symbol(Image& img);

/// If an image has alpha, try to save it if it has only one color
void fill_alpha(Image& img, int w, int h);

// ----------------------------------------------------------------------------- : Simplify symbol

/// Simplify a symbol
void simplify_symbol(Symbol&);

/// Simplify a symbol parts, i.e. use bezier curves instead of lots of lines
void simplify_symbol_shape(SymbolShape&);

