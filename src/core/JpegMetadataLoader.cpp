// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "JpegMetadataLoader.h"

#include <QDebug>
#include <QIODevice>
#include <QSize>
#include <QtTypes>
#include <algorithm>
#include <array>
#include <cassert>
#include <csetjmp>
#include <cstddef>

#include "Dpm.h"
#include "ImageMetadata.h"
#include "ImageMetadataLoader.h"
#include "NonCopyable.h"
#include "VirtualFunction.h"

extern "C" {
#include <jpeglib.h>
}

namespace {
constexpr std::size_t kInputBufferSize{ 4096 };
constexpr JOCTET kJpegMarkerPrefix{ 0xFFU };
constexpr int kCentimetersPerMeter{ 100 };

/*======================== JpegDecompressionHandle =======================*/

class JpegDecompressHandle : private NonCopyable {
 public:
  JpegDecompressHandle(jpeg_error_mgr* errMgr, jpeg_source_mgr* srcMgr);

  JpegDecompressHandle(const JpegDecompressHandle&) = delete;
  JpegDecompressHandle& operator=(const JpegDecompressHandle&) = delete;
  JpegDecompressHandle(JpegDecompressHandle&&) = delete;
  JpegDecompressHandle& operator=(JpegDecompressHandle&&) = delete;

  ~JpegDecompressHandle();

  jpeg_decompress_struct* ptr() { return &m_info; }

  jpeg_decompress_struct* operator->() { return &m_info; }

 private:
  jpeg_decompress_struct m_info{};
};


JpegDecompressHandle::JpegDecompressHandle(jpeg_error_mgr* errMgr, jpeg_source_mgr* srcMgr) {
  m_info.err = errMgr;
  jpeg_create_decompress(&m_info);
  m_info.src = srcMgr;
}

JpegDecompressHandle::~JpegDecompressHandle() {
  jpeg_destroy_decompress(&m_info);
}

/*============================ JpegSourceManager =========================*/

class JpegSourceManager : public jpeg_source_mgr, private NonCopyable {
 public:
  explicit JpegSourceManager(QIODevice& ioDevice);

 private:
  static void initSource(j_decompress_ptr cinfo);

  static boolean fillInputBuffer(j_decompress_ptr cinfo);

  boolean fillInputBufferImpl();

  static void skipInputData(j_decompress_ptr cinfo, long numBytes);

  void skipInputDataImpl(long numBytes);

  static void termSource(j_decompress_ptr cinfo);

  static JpegSourceManager* object(j_decompress_ptr cinfo);

  QIODevice& m_device;
  std::array<JOCTET, kInputBufferSize> m_buffer{};
};


JpegSourceManager::JpegSourceManager(QIODevice& ioDevice) : jpeg_source_mgr(), m_device(ioDevice) {
  init_source = &JpegSourceManager::initSource;
  fill_input_buffer = &JpegSourceManager::fillInputBuffer;
  skip_input_data = &JpegSourceManager::skipInputData;
  resync_to_restart = &jpeg_resync_to_restart;
  term_source = &JpegSourceManager::termSource;
  bytes_in_buffer = 0;
  next_input_byte = m_buffer.data();
}

void JpegSourceManager::initSource([[maybe_unused]] j_decompress_ptr cinfo) {
  // No-op.
}

boolean JpegSourceManager::fillInputBuffer(j_decompress_ptr cinfo) {
  return object(cinfo)->fillInputBufferImpl();
}

boolean JpegSourceManager::fillInputBufferImpl() {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const qint64 bytesRead = m_device.read(reinterpret_cast<char*>(m_buffer.data()), static_cast<qint64>(m_buffer.size()));
  if (bytesRead > 0) {
    bytes_in_buffer = static_cast<std::size_t>(bytesRead);
  } else {
    // Insert a fake EOI marker.
    m_buffer[0] = kJpegMarkerPrefix;
    m_buffer[1] = JPEG_EOI;
    bytes_in_buffer = 2;
  }
  next_input_byte = m_buffer.data();
  return 1;
}

void JpegSourceManager::skipInputData(j_decompress_ptr cinfo, long numBytes) {
  object(cinfo)->skipInputDataImpl(numBytes);
}

void JpegSourceManager::skipInputDataImpl(long numBytes) {
  if (numBytes <= 0) {
    return;
  }

  auto remainingBytes = static_cast<std::size_t>(numBytes);
  while (remainingBytes > bytes_in_buffer) {
    remainingBytes -= bytes_in_buffer;
    fillInputBufferImpl();
  }
  next_input_byte += remainingBytes;
  bytes_in_buffer -= remainingBytes;
}

void JpegSourceManager::termSource([[maybe_unused]] j_decompress_ptr cinfo) {
  // No-op.
}

JpegSourceManager* JpegSourceManager::object(j_decompress_ptr cinfo) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
  return static_cast<JpegSourceManager*>(cinfo->src);
}

/*============================= JpegErrorManager ===========================*/

class JpegErrorManager : public jpeg_error_mgr, private NonCopyable {
 public:
  JpegErrorManager();

  jmp_buf& jmpBuf() { return m_jmpBuf; }

 private:
  static void errorExit(j_common_ptr cinfo);

  static JpegErrorManager* object(j_common_ptr cinfo);

  jmp_buf m_jmpBuf{};
};


JpegErrorManager::JpegErrorManager() : jpeg_error_mgr() {
  jpeg_std_error(this);
  error_exit = &JpegErrorManager::errorExit;
}

void JpegErrorManager::errorExit(j_common_ptr cinfo) {
  // NOLINTNEXTLINE(modernize-avoid-setjmp-longjmp,cppcoreguidelines-pro-bounds-array-to-pointer-decay)
  longjmp(object(cinfo)->jmpBuf(), 1);
}

JpegErrorManager* JpegErrorManager::object(j_common_ptr cinfo) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
  return static_cast<JpegErrorManager*>(cinfo->err);
}
}  // namespace

/*============================= JpegMetadataLoader ==========================*/

ImageMetadataLoader::Status JpegMetadataLoader::loadMetadata(QIODevice& ioDevice,
                                                             const VirtualFunction<void, const ImageMetadata&>& out) {
  if (!ioDevice.isReadable()) {
    return Status::GENERIC_ERROR;
  }

  static constexpr std::array<char, 3> kJpegSignature{ static_cast<char>(0xff), static_cast<char>(0xd8),
                                                       static_cast<char>(0xff) };

  std::array<char, kJpegSignature.size()> signature{};
  if (ioDevice.peek(signature.data(), static_cast<qint64>(signature.size())) != static_cast<qint64>(signature.size())) {
    return Status::FORMAT_NOT_RECOGNIZED;
  }
  if (!std::ranges::equal(kJpegSignature, signature)) {
    return Status::FORMAT_NOT_RECOGNIZED;
  }

  JpegErrorManager errMgr;
  // NOLINTNEXTLINE(modernize-avoid-setjmp-longjmp,cppcoreguidelines-pro-bounds-array-to-pointer-decay)
  if (setjmp(errMgr.jmpBuf())) {
    // Returning from longjmp().
    return Status::GENERIC_ERROR;
  }

  JpegSourceManager srcMgr(ioDevice);
  JpegDecompressHandle cinfo(&errMgr, &srcMgr);

  const int headerStatus = jpeg_read_header(cinfo.ptr(), 0);
  if (headerStatus == JPEG_HEADER_TABLES_ONLY) {
    return Status::NO_IMAGES;
  }

  // The other possible value is JPEG_SUSPENDED, but we never suspend it.
  assert(headerStatus == JPEG_HEADER_OK);

  if (!jpeg_start_decompress(cinfo.ptr())) {
    // libjpeg doesn't support all compression types.
    return Status::GENERIC_ERROR;
  }

  const QSize size(cinfo->image_width, cinfo->image_height);
  Dpi dpi;
  if (cinfo->density_unit == 1) {
    // Dots per inch.
    dpi = Dpi(cinfo->X_density, cinfo->Y_density);
  } else if (cinfo->density_unit == 2) {
    // Dots per centimeter.
    dpi = static_cast<Dpi>(Dpm(cinfo->X_density * kCentimetersPerMeter, cinfo->Y_density * kCentimetersPerMeter));
  }

  out(ImageMetadata(size, dpi));
  return Status::LOADED;
}  // JpegMetadataLoader::loadMetadata
