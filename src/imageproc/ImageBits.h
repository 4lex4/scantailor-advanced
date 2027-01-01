// Copyright (C) 2026  ScanTailor Advanced contributors
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QImage>
#include <cassert>
#include <cstddef>
#include <type_traits>

namespace imageproc {

/**
 * \brief Returns a typed mutable pointer to the raw pixel buffer of a QImage.
 *
 * Qt's QImage::bits() always returns \c uchar*, even for multi-byte pixel formats
 * such as \c Format_RGB32, \c Format_ARGB32, \c Format_ARGB32_Premultiplied,
 * \c Format_RGB16, or 32-bit word-packed \c Format_Mono. High-performance image
 * processing loops operate directly on scanlines of typed pixels (e.g., \c std::uint32_t,
 * \c QRgb, \c std::uint16_t) rather than calling \c QImage::pixel() / \c setPixel().
 *
 * Centralizing the unavoidable \c reinterpret_cast here guarantees:
 *  - \p PixelType is a trivially copyable, non-const value type.
 *  - Each scanline's byte stride (\c bytesPerLine()) is an exact multiple of
 *    \c sizeof(PixelType) (guaranteed by QImage's 32-bit scanline alignment for
 *    16-bit and 32-bit formats).
 *  - Qt's copy-on-write detach semantics are preserved because this overload calls
 *    non-const \c QImage::bits().
 *
 * \tparam PixelType The target pixel element type (e.g., \c std::uint32_t, \c QRgb, \c std::uint16_t).
 * \param image Non-const QImage whose buffer will be accessed for reading and writing.
 * \return Typed pointer to the first pixel of scanline 0, or \c nullptr if \p image is null.
 */
template <typename PixelType>
[[nodiscard]] PixelType* pixelData(QImage& image) {
  static_assert(std::is_trivially_copyable_v<PixelType>, "PixelType must be trivially copyable");
  static_assert(!std::is_const_v<PixelType>, "Use the const QImage overload for const pixel access");
  assert(image.bytesPerLine() % static_cast<int>(sizeof(PixelType)) == 0);
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return reinterpret_cast<PixelType*>(image.bits());
}

/**
 * \brief Returns a typed read-only pointer to the raw pixel buffer of a const QImage.
 *
 * Unlike the mutable overload, this calls \c QImage::constBits(), avoiding an
 * unnecessary copy-on-write deep copy when reading shared QImage instances.
 *
 * \tparam PixelType The target pixel element type (e.g., \c std::uint32_t, \c QRgb, \c std::uint16_t).
 * \param image Const QImage whose buffer will be accessed for reading only.
 * \return Const typed pointer to the first pixel of scanline 0, or \c nullptr if \p image is null.
 * \see pixelData(QImage&)
 */
template <typename PixelType>
[[nodiscard]] const PixelType* pixelData(const QImage& image) {
  static_assert(std::is_trivially_copyable_v<PixelType>, "PixelType must be trivially copyable");
  static_assert(!std::is_const_v<PixelType>, "Pass non-const PixelType; constness is added automatically");
  assert(image.bytesPerLine() % static_cast<int>(sizeof(PixelType)) == 0);
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return reinterpret_cast<const PixelType*>(image.constBits());
}

}  // namespace imageproc

