// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PngMetadataLoader.h"

#include <png.h>
#include <pngconf.h>

#include <QIODevice>
#include <QSize>
#include <QtTypes>
#include <array>
#include <csetjmp>
#include <cstddef>

#include "Dpm.h"
#include "ImageMetadata.h"
#include "ImageMetadataLoader.h"
#include "NonCopyable.h"
#include "VirtualFunction.h"

namespace {
constexpr std::size_t kPngSignatureSize{ 8 };

class PngHandle : private NonCopyable {
 public:
  PngHandle();

  PngHandle(const PngHandle&) = delete;
  PngHandle& operator=(const PngHandle&) = delete;
  PngHandle(PngHandle&&) = delete;
  PngHandle& operator=(PngHandle&&) = delete;

  ~PngHandle();

  [[nodiscard]] png_structp handle() const { return m_png; }

  [[nodiscard]] png_infop info() const { return m_info; }

 private:
  png_structp m_png;
  png_infop m_info{ nullptr };
};


PngHandle::PngHandle() : m_png(png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr)) {
  if (!m_png) {
    throw std::bad_alloc();
  }
  m_info = png_create_info_struct(m_png);
  if (!m_info) {
    throw std::bad_alloc();
  }
}

PngHandle::~PngHandle() {
  png_destroy_read_struct(&m_png, &m_info, nullptr);
}

void readFn(png_structp pngPtr, png_bytep data, png_size_t length) {
  auto* ioDevice = static_cast<QIODevice*>(png_get_io_ptr(pngPtr));
  while (length > 0) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const qint64 read = ioDevice->read(reinterpret_cast<char*>(data), static_cast<qint64>(length));
    if (read <= 0) {
      png_error(pngPtr, "Read Error");
      return;
    }
    length -= static_cast<png_size_t>(read);
  }
}
}  // namespace

ImageMetadataLoader::Status PngMetadataLoader::loadMetadata(QIODevice& ioDevice,
                                                            const VirtualFunction<void, const ImageMetadata&>& out) {
  if (!ioDevice.isReadable()) {
    return Status::GENERIC_ERROR;
  }

  std::array<char, kPngSignatureSize> rawSignature{};
  if (ioDevice.peek(rawSignature.data(), static_cast<qint64>(kPngSignatureSize))
      != static_cast<qint64>(kPngSignatureSize)) {
    return Status::FORMAT_NOT_RECOGNIZED;
  }

  std::array<png_byte, kPngSignatureSize> signature{};
  for (std::size_t i = 0; i < kPngSignatureSize; ++i) {
    signature[i] = static_cast<png_byte>(rawSignature[i]);
  }

  if (png_sig_cmp(signature.data(), 0, signature.size()) != 0) {
    return Status::FORMAT_NOT_RECOGNIZED;
  }

  const PngHandle png;

  // NOLINTNEXTLINE(modernize-avoid-setjmp-longjmp)
  if (setjmp(png_jmpbuf(png.handle()))) {
    return Status::GENERIC_ERROR;
  }

  png_set_read_fn(png.handle(), &ioDevice, &readFn);
  png_read_info(png.handle(), png.info());

  QSize size;
  Dpi dpi;
  size.setWidth(static_cast<int>(png_get_image_width(png.handle(), png.info())));
  size.setHeight(static_cast<int>(png_get_image_height(png.handle(), png.info())));
  png_uint_32 resX{ 0 };
  png_uint_32 resY{ 0 };
  int unitType{ 0 };
  if (png_get_pHYs(png.handle(), png.info(), &resX, &resY, &unitType)) {
    if (unitType == PNG_RESOLUTION_METER) {
      dpi = Dpi(Dpm(static_cast<int>(resX), static_cast<int>(resY)));
    }
  }

  out(ImageMetadata(size, dpi));
  return Status::LOADED;
}  // PngMetadataLoader::loadMetadata
