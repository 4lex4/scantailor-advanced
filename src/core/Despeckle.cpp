// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Despeckle.h"

#include <BinaryImage.h>
#include <Connectivity.h>
#include <ConnectivityMap.h>

#include <QDebug>
#include <QImage>
#include <QtNumeric>
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "DebugImages.h"
#include "Dpi.h"
#include "FastQueue.h"
#include "TaskStatus.h"

/**
 * \file
 * The idea of this despeckling algorithm is as follows:
 * \li The connected components that are larger than the specified threshold
 * are marked as non-garbage.
 * \li If a connected component is close enough to a non-garbage component
 * and their sizes are comparable or the non-garbage one is larger, then
 * the other one is also marked as non-garbage.
 *
 * The last step may be repeated until no new components are marked.
 * as non-garbage.
 */

using namespace imageproc;

namespace {
/**
 * We treat vertical distances differently from the horizontal ones.
 * We want horizontal proximity to have greater weight, so we
 * multiply the vertical component distances by VERTICAL_SCALE,
 * so that the distance is not:\n
 * std::sqrt(dx^2 + dy^2)\n
 * but:\n
 * std::sqrt(dx^2 + (VERTICAL_SCALE*dy)^2)\n
 * Keep in mind that we actually operate on squared distances,
 * so we don't need to take that square root.
 */
constexpr int kVerticalScale{ 2 };
constexpr int kVerticalScaleSq{ kVerticalScale * kVerticalScale };

constexpr double kReferenceDpi{ 300.0 };

constexpr double kCautiousParentWeight{ 0.125 };
constexpr double kCautiousDistFactor{ 10.0 };
constexpr int kCautiousBigObjectThreshold{ 7 };

constexpr double kNormalParentWeight{ 0.175 };
constexpr double kNormalDistFactor{ 6.5 };
constexpr int kNormalBigObjectThreshold{ 12 };

constexpr double kAggressiveParentWeight{ 0.225 };
constexpr double kAggressiveDistFactor{ 3.5 };
constexpr int kAggressiveBigObjectThreshold{ 17 };

constexpr double kLevelParentWeightSlope{ 0.05 };
constexpr double kLevelParentWeightOffset{ 0.075 };
constexpr double kLevelDistQuadraticCoef{ 0.25 };
constexpr double kLevelDistLinearCoef{ 4.25 };
constexpr double kLevelDistConstCoef{ 14.0 };
constexpr double kLevelBigObjectSlope{ 5.0 };
constexpr double kLevelBigObjectOffset{ 2.0 };

constexpr unsigned int kBitsPerWordShift{ 5U };
constexpr unsigned int kBitsPerWordMask{ 31U };

struct Settings {
  /**
   * When multiplied by the number of pixels in a connected component,
   * gives the minimum size (in terms of the number of pixels) of a connected
   * component we may attach it to.
   */
  double minRelativeParentWeight;

  /**
   * When multiplied by the number of pixels in a connected component,
   * gives the maximum squared distance to another connected component
   * we may attach it to.
   */
  uint32_t pixelsToSqDist;

  /**
   * Defines the minimum width or height in pixels that will guarantee
   * the object won't be removed.
   */
  int bigObjectThreshold;

  static Settings get(Despeckle::Level level, const Dpi& dpi);

  static Settings get(double level, const Dpi& dpi);
};

Settings Settings::get(const Despeckle::Level level, const Dpi& dpi) {
  Settings settings{};

  const int minDpi = std::min(dpi.horizontal(), dpi.vertical());
  const double dpiFactor = minDpi / kReferenceDpi;
  // To silence compiler's warnings.
  settings.minRelativeParentWeight = 0;
  settings.pixelsToSqDist = 0;
  settings.bigObjectThreshold = 0;

  switch (level) {
    case Despeckle::Level::CAUTIOUS:
      settings.minRelativeParentWeight = kCautiousParentWeight * dpiFactor;
      settings.pixelsToSqDist = static_cast<uint32_t>(std::pow(kCautiousDistFactor, 2));
      settings.bigObjectThreshold = qRound(kCautiousBigObjectThreshold * dpiFactor);
      break;
    case Despeckle::Level::NORMAL:
      settings.minRelativeParentWeight = kNormalParentWeight * dpiFactor;
      settings.pixelsToSqDist = static_cast<uint32_t>(std::pow(kNormalDistFactor, 2));
      settings.bigObjectThreshold = qRound(kNormalBigObjectThreshold * dpiFactor);
      break;
    case Despeckle::Level::AGGRESSIVE:
      settings.minRelativeParentWeight = kAggressiveParentWeight * dpiFactor;
      settings.pixelsToSqDist = static_cast<uint32_t>(std::pow(kAggressiveDistFactor, 2));
      settings.bigObjectThreshold = qRound(kAggressiveBigObjectThreshold * dpiFactor);
      break;
  }
  return settings;
}

Settings Settings::get(const double level, const Dpi& dpi) {
  Settings settings{};

  const int minDpi = std::min(dpi.horizontal(), dpi.vertical());
  const double dpiFactor = minDpi / kReferenceDpi;

  settings.minRelativeParentWeight = (kLevelParentWeightSlope * level + kLevelParentWeightOffset) * dpiFactor;
  settings.pixelsToSqDist = static_cast<uint32_t>(
      std::pow(kLevelDistQuadraticCoef * std::pow(level, 2) - kLevelDistLinearCoef * level + kLevelDistConstCoef, 2));
  settings.bigObjectThreshold = qRound((kLevelBigObjectSlope * level + kLevelBigObjectOffset) * dpiFactor);
  return settings;
}

class Component {
 public:
  static constexpr uint32_t kAnchoredToBig{ uint32_t{ 1 } << 31U };
  static constexpr uint32_t kAnchoredToSmall{ uint32_t{ 1 } << 30U };
  static constexpr uint32_t kTagMask{ kAnchoredToBig | kAnchoredToSmall };

  [[nodiscard]] uint32_t numPixels() const { return m_numPixels; }

  void incrementPixels() { ++m_numPixels; }

  void setNumPixels(uint32_t count) { m_numPixels = count; }

  [[nodiscard]] uint32_t anchoredToBig() const { return m_numPixels & kAnchoredToBig; }

  void setAnchoredToBig() { m_numPixels |= kAnchoredToBig; }

  [[nodiscard]] uint32_t anchoredToSmall() const { return m_numPixels & kAnchoredToSmall; }

  void setAnchoredToSmall() { m_numPixels |= kAnchoredToSmall; }

  [[nodiscard]] bool anchoredToSmallButNotBig() const { return (m_numPixels & kTagMask) == kAnchoredToSmall; }

  void clearTags() { m_numPixels &= ~kTagMask; }

 private:
  /**
   * Lower 30 bits: the number of pixels in the connected component.
   * Higher 2 bits: tags.
   */
  uint32_t m_numPixels{ 0 };
};

class BoundingBox {
 public:
  [[nodiscard]] int width() const { return m_right - m_left + 1; }

  [[nodiscard]] int height() const { return m_bottom - m_top + 1; }

  void extend(int x, int y) {
    m_top = std::min(m_top, y);
    m_left = std::min(m_left, x);
    m_bottom = std::max(m_bottom, y);
    m_right = std::max(m_right, x);
  }

 private:
  int m_top{ std::numeric_limits<int>::max() };
  int m_left{ std::numeric_limits<int>::max() };
  int m_bottom{ std::numeric_limits<int>::min() };
  int m_right{ std::numeric_limits<int>::min() };
};

class Distance {
 public:
  constexpr Distance() = default;
  constexpr Distance(int16_t xCoord, int16_t yCoord) : m_x(xCoord), m_y(yCoord) {}

  static constexpr Distance zero() { return { 0, 0 }; }

  static constexpr Distance special() {
    constexpr int16_t kMaxCoord{ std::numeric_limits<int16_t>::max() };
    return { kMaxCoord, kMaxCoord };
  }

  bool operator==(const Distance& other) const = default;

  [[nodiscard]] int16_t x() const { return m_x; }

  [[nodiscard]] int16_t y() const { return m_y; }

  void setX(int16_t xCoord) { m_x = xCoord; }

  void decX() { --m_x; }

  void incX() { ++m_x; }

  void decY() { --m_y; }

  void incY() { ++m_y; }

  void reset(int xCoord) {
    m_x = static_cast<int16_t>(std::numeric_limits<int16_t>::max() - xCoord);
    m_y = 0;
  }

  [[nodiscard]] uint32_t sqdist() const {
    const int xVal = m_x;
    const int yVal = m_y;
    return static_cast<uint32_t>(xVal * xVal + kVerticalScaleSq * yVal * yVal);
  }

 private:
  int16_t m_x{ 0 };
  int16_t m_y{ 0 };
};

/**
 * \brief A bidirectional association between two connected components.
 */
class Connection {
 public:
  Connection(uint32_t lbl1, uint32_t lbl2)
      : m_lesserLabel(lbl1 < lbl2 ? lbl1 : lbl2), m_greaterLabel(lbl1 < lbl2 ? lbl2 : lbl1) {}

  [[nodiscard]] uint32_t lesserLabel() const { return m_lesserLabel; }

  [[nodiscard]] uint32_t greaterLabel() const { return m_greaterLabel; }

  bool operator<(const Connection& rhs) const {
    if (m_lesserLabel < rhs.m_lesserLabel) {
      return true;
    } else if (m_lesserLabel > rhs.m_lesserLabel) {
      return false;
    } else {
      return m_greaterLabel < rhs.m_greaterLabel;
    }
  }

  bool operator==(const Connection& other) const {
    return (m_lesserLabel == other.m_lesserLabel) && (m_greaterLabel == other.m_greaterLabel);
  }

  struct hash {
    std::size_t operator()(const Connection& connection) const noexcept {
      return std::hash<uint32_t>()(connection.lesserLabel()) ^ (std::hash<uint32_t>()(connection.greaterLabel()) << 1U);
    }
  };

 private:
  uint32_t m_lesserLabel;
  uint32_t m_greaterLabel;
};

/**
 * \brief A directional association between two connected components.
 */
class TargetSourceConn {
 public:
  TargetSourceConn(uint32_t tgt, uint32_t src) : m_target(tgt), m_source(src) {}

  [[nodiscard]] uint32_t target() const { return m_target; }

  [[nodiscard]] uint32_t source() const { return m_source; }

  /**
   * The ordering is by target then source.  It's designed to be able
   * to quickly locate all associations involving a specific target.
   */
  auto operator<=>(const TargetSourceConn& rhs) const = default;

 private:
  uint32_t m_target; /**< The label of the target connected component. */
  uint32_t m_source; /**< The label of the source connected component. */
};

/**
 * \brief If the association didn't exist, create it,
 *        otherwise the minimum distance.
 */
void updateDistance(std::unordered_map<Connection, uint32_t, Connection::hash>& conns,
                    uint32_t label1,
                    uint32_t label2,
                    uint32_t sqdist) {
  using Connections = std::unordered_map<Connection, uint32_t, Connection::hash>;

  const Connection conn(label1, label2);
  const auto it(conns.find(conn));
  if (it == conns.end()) {
    conns.insert(Connections::value_type(conn, sqdist));
  } else if (sqdist < it->second) {
    it->second = sqdist;
  }
}

/**
 * \brief Tag the source component with ANCHORED_TO_SMALL, ANCHORED_TO_BIG
 *        or none of the above.
 */
void tagSourceComponent(Component& source, const Component& target, uint32_t sqdist, const Settings& settings) {
  if (source.anchoredToBig()) {
    // No point in setting ANCHORED_TO_SMALL.
    return;
  }

  if (sqdist > source.numPixels() * settings.pixelsToSqDist) {
    // Too far.
    return;
  }

  if (target.numPixels() >= settings.minRelativeParentWeight * source.numPixels()) {
    source.setAnchoredToBig();
  } else {
    source.setAnchoredToSmall();
  }
}

/**
 * Check if the component may be attached to another one.
 * Attaching a component to another one will preserve the component
 * being attached, provided that the one it's attached to is also preserved.
 */
bool canBeAttachedTo(const Component& comp, const Component& target, uint32_t sqdist, const Settings& settings) {
  if (sqdist <= comp.numPixels() * settings.pixelsToSqDist) {
    if (target.numPixels() >= comp.numPixels() * settings.minRelativeParentWeight) {
      return true;
    }
  }
  return false;
}

void voronoi(ConnectivityMap& cmap, std::vector<Distance>& dist) {
  const int width = cmap.size().width() + 2;
  const int height = cmap.size().height() + 2;

  assert(dist.empty());
  dist.resize(static_cast<size_t>(width) * static_cast<size_t>(height), Distance::zero());

  std::vector<uint32_t> sqdists(static_cast<size_t>(width) * 2, 0);
  uint32_t* prevSqdistLine = &sqdists[0];
  uint32_t* thisSqdistLine = &sqdists[width];

  Distance* distLine = &dist[0];
  uint32_t* cmapLine = cmap.paddedData();
  if (!cmapLine) {
    return;
  }
  distLine[0].reset(0);
  prevSqdistLine[0] = distLine[0].sqdist();
  for (int x = 1; x < width; ++x) {
    distLine[x].setX(static_cast<int16_t>(distLine[x - 1].x() - 1));
    prevSqdistLine[x] = prevSqdistLine[x - 1] - (2 * static_cast<int>(distLine[x - 1].x())) + 1;
  }

  // Top to bottom scan.
  for (int y = 1; y < height; ++y) {
    distLine += width;
    cmapLine += width;
    distLine[0].reset(0);
    distLine[width - 1].reset(width - 1);
    thisSqdistLine[0] = distLine[0].sqdist();
    thisSqdistLine[width - 1] = distLine[width - 1].sqdist();
    // Left to right scan.
    for (int x = 1; x < width - 1; ++x) {
      if (cmapLine[x]) {
        thisSqdistLine[x] = 0;
        assert(distLine[x] == Distance::zero());
        continue;
      }

      // Propagate from left.
      Distance leftDist = distLine[x - 1];
      uint32_t sqdistLeft = thisSqdistLine[x - 1];
      sqdistLeft += 1 - (2 * static_cast<int>(leftDist.x()));
      // Propagate from top.
      Distance topDist = distLine[x - width];
      uint32_t sqdistTop = prevSqdistLine[x];
      sqdistTop += kVerticalScaleSq - 2 * kVerticalScaleSq * static_cast<int>(topDist.y());

      if (sqdistLeft < sqdistTop) {
        thisSqdistLine[x] = sqdistLeft;
        leftDist.decX();
        distLine[x] = leftDist;
        cmapLine[x] = cmapLine[x - 1];
      } else {
        thisSqdistLine[x] = sqdistTop;
        topDist.decY();
        distLine[x] = topDist;
        cmapLine[x] = cmapLine[x - width];
      }
    }

    // Right to left scan.
    for (int x = width - 2; x >= 1; --x) {
      // Propagate from right.
      Distance rightDist = distLine[x + 1];
      uint32_t sqdistRight = thisSqdistLine[x + 1];
      sqdistRight += 1 + (2 * static_cast<int>(rightDist.x()));

      if (sqdistRight < thisSqdistLine[x]) {
        thisSqdistLine[x] = sqdistRight;
        rightDist.incX();
        distLine[x] = rightDist;
        cmapLine[x] = cmapLine[x + 1];
      }
    }

    std::swap(thisSqdistLine, prevSqdistLine);
  }

  // Bottom to top scan.
  for (int y = height - 2; y >= 1; --y) {
    distLine -= width;
    cmapLine -= width;
    distLine[0].reset(0);
    distLine[width - 1].reset(width - 1);
    thisSqdistLine[0] = distLine[0].sqdist();
    thisSqdistLine[width - 1] = distLine[width - 1].sqdist();
    // Right to left scan.
    for (int x = width - 2; x >= 1; --x) {
      // Propagate from right.
      Distance rightDist = distLine[x + 1];
      uint32_t sqdistRight = thisSqdistLine[x + 1];
      sqdistRight += 1 + (2 * static_cast<int>(rightDist.x()));
      // Propagate from bottom.
      Distance bottomDist = distLine[x + width];
      uint32_t sqdistBottom = prevSqdistLine[x];
      sqdistBottom += kVerticalScaleSq + 2 * kVerticalScaleSq * static_cast<int>(bottomDist.y());

      thisSqdistLine[x] = distLine[x].sqdist();

      if (sqdistRight < thisSqdistLine[x]) {
        thisSqdistLine[x] = sqdistRight;
        rightDist.incX();
        distLine[x] = rightDist;
        assert(cmapLine[x] == 0 || cmapLine[x + 1] != 0);
        cmapLine[x] = cmapLine[x + 1];
      }
      if (sqdistBottom < thisSqdistLine[x]) {
        thisSqdistLine[x] = sqdistBottom;
        bottomDist.incY();
        distLine[x] = bottomDist;
        assert(cmapLine[x] == 0 || cmapLine[x + width] != 0);
        cmapLine[x] = cmapLine[x + width];
      }
    }
    // Left to right scan.
    for (int x = 1; x < width - 1; ++x) {
      // Propagate from left.
      Distance leftDist = distLine[x - 1];
      uint32_t sqdistLeft = thisSqdistLine[x - 1];
      sqdistLeft += 1 - (2 * static_cast<int>(leftDist.x()));

      if (sqdistLeft < thisSqdistLine[x]) {
        thisSqdistLine[x] = sqdistLeft;
        leftDist.decX();
        distLine[x] = leftDist;
        assert(cmapLine[x] == 0 || cmapLine[x - 1] != 0);
        cmapLine[x] = cmapLine[x - 1];
      }
    }

    std::swap(thisSqdistLine, prevSqdistLine);
  }
}  // voronoi

void voronoiSpecial(ConnectivityMap& cmap, std::vector<Distance>& dist, const Distance specialDistance) {
  const int width = cmap.size().width() + 2;
  const int height = cmap.size().height() + 2;

  std::vector<uint32_t> sqdists(static_cast<size_t>(width) * 2, 0);
  uint32_t* prevSqdistLine = &sqdists[0];
  uint32_t* thisSqdistLine = &sqdists[width];

  Distance* distLine = &dist[0];
  uint32_t* cmapLine = cmap.paddedData();

  distLine[0].reset(0);
  prevSqdistLine[0] = distLine[0].sqdist();
  for (int x = 1; x < width; ++x) {
    distLine[x].setX(static_cast<int16_t>(distLine[x - 1].x() - 1));
    prevSqdistLine[x] = prevSqdistLine[x - 1] - (2 * static_cast<int>(distLine[x - 1].x())) + 1;
  }

  // Top to bottom scan.
  for (int y = 1; y < height - 1; ++y) {
    distLine += width;
    cmapLine += width;
    distLine[0].reset(0);
    distLine[width - 1].reset(width - 1);
    thisSqdistLine[0] = distLine[0].sqdist();
    thisSqdistLine[width - 1] = distLine[width - 1].sqdist();
    // Left to right scan.
    for (int x = 1; x < width - 1; ++x) {
      if (distLine[x] == specialDistance) {
        continue;
      }

      thisSqdistLine[x] = distLine[x].sqdist();
      // Propagate from left.
      Distance leftDist = distLine[x - 1];
      if (leftDist != specialDistance) {
        uint32_t sqdistLeft = thisSqdistLine[x - 1];
        sqdistLeft += 1 - (2 * static_cast<int>(leftDist.x()));
        if (sqdistLeft < thisSqdistLine[x]) {
          thisSqdistLine[x] = sqdistLeft;
          leftDist.decX();
          distLine[x] = leftDist;
          assert(cmapLine[x] == 0 || cmapLine[x - 1] != 0);
          cmapLine[x] = cmapLine[x - 1];
        }
      }
      // Propagate from top.
      Distance topDist = distLine[x - width];
      if (topDist != specialDistance) {
        uint32_t sqdistTop = prevSqdistLine[x];
        sqdistTop += kVerticalScaleSq - 2 * kVerticalScaleSq * static_cast<int>(topDist.y());
        if (sqdistTop < thisSqdistLine[x]) {
          thisSqdistLine[x] = sqdistTop;
          topDist.decY();
          distLine[x] = topDist;
          assert(cmapLine[x] == 0 || cmapLine[x - width] != 0);
          cmapLine[x] = cmapLine[x - width];
        }
      }
    }

    // Right to left scan.
    for (int x = width - 2; x >= 1; --x) {
      if (distLine[x] == specialDistance) {
        continue;
      }
      // Propagate from right.
      Distance rightDist = distLine[x + 1];
      if (rightDist != specialDistance) {
        uint32_t sqdistRight = thisSqdistLine[x + 1];
        sqdistRight += 1 + (2 * static_cast<int>(rightDist.x()));
        if (sqdistRight < thisSqdistLine[x]) {
          thisSqdistLine[x] = sqdistRight;
          rightDist.incX();
          distLine[x] = rightDist;
          assert(cmapLine[x] == 0 || cmapLine[x + 1] != 0);
          cmapLine[x] = cmapLine[x + 1];
        }
      }
    }

    std::swap(thisSqdistLine, prevSqdistLine);
  }

  // Bottom to top scan.
  for (int y = height - 2; y >= 1; --y) {
    distLine -= width;
    cmapLine -= width;
    distLine[0].reset(0);
    distLine[width - 1].reset(width - 1);
    thisSqdistLine[0] = distLine[0].sqdist();
    thisSqdistLine[width - 1] = distLine[width - 1].sqdist();
    // Right to left scan.
    for (int x = width - 2; x >= 1; --x) {
      if (distLine[x] == specialDistance) {
        continue;
      }

      thisSqdistLine[x] = distLine[x].sqdist();
      // Propagate from right.
      Distance rightDist = distLine[x + 1];
      if (rightDist != specialDistance) {
        uint32_t sqdistRight = thisSqdistLine[x + 1];
        sqdistRight += 1 + (2 * static_cast<int>(rightDist.x()));
        if (sqdistRight < thisSqdistLine[x]) {
          thisSqdistLine[x] = sqdistRight;
          rightDist.incX();
          distLine[x] = rightDist;
          assert(cmapLine[x] == 0 || cmapLine[x + 1] != 0);
          cmapLine[x] = cmapLine[x + 1];
        }
      }
      // Propagate from bottom.
      Distance bottomDist = distLine[x + width];
      if (bottomDist != specialDistance) {
        uint32_t sqdistBottom = prevSqdistLine[x];
        sqdistBottom += kVerticalScaleSq + 2 * kVerticalScaleSq * static_cast<int>(bottomDist.y());
        if (sqdistBottom < thisSqdistLine[x]) {
          thisSqdistLine[x] = sqdistBottom;
          bottomDist.incY();
          distLine[x] = bottomDist;
          assert(cmapLine[x] == 0 || cmapLine[x + width] != 0);
          cmapLine[x] = cmapLine[x + width];
        }
      }
    }

    // Left to right scan.
    for (int x = 1; x < width - 1; ++x) {
      if (distLine[x] == specialDistance) {
        continue;
      }
      // Propagate from left.
      Distance leftDist = distLine[x - 1];
      if (leftDist != specialDistance) {
        uint32_t sqdistLeft = thisSqdistLine[x - 1];
        sqdistLeft += 1 - (2 * static_cast<int>(leftDist.x()));
        if (sqdistLeft < thisSqdistLine[x]) {
          thisSqdistLine[x] = sqdistLeft;
          leftDist.decX();
          distLine[x] = leftDist;
          assert(cmapLine[x] == 0 || cmapLine[x - 1] != 0);
          cmapLine[x] = cmapLine[x - 1];
        }
      }
    }

    std::swap(thisSqdistLine, prevSqdistLine);
  }
}  // voronoiSpecial

/**
 * Calculate the minimum distance between components from neighboring
 * Voronoi segments.
 */
void voronoiDistances(const ConnectivityMap& cmap,
                      const std::vector<Distance>& distanceMatrix,
                      std::unordered_map<Connection, uint32_t, Connection::hash>& conns) {
  const int width = cmap.size().width();
  const int height = cmap.size().height();

  const std::array<int, 4> offsets{ -cmap.stride(), -1, 1, cmap.stride() };

  const uint32_t* const cmapData = cmap.data();
  const Distance* const distanceData = &distanceMatrix[0] + width + 3;
  for (int y = 0, offset = 0; y < height; ++y, offset += 2) {
    for (int x = 0; x < width; ++x, ++offset) {
      const uint32_t label = cmapData[offset];
      assert(label != 0);

      const int x1 = x + distanceData[offset].x();
      const int y1 = y + distanceData[offset].y();

      for (const int i : offsets) {
        const int nbhOffset = offset + i;
        const uint32_t nbhLabel = cmapData[nbhOffset];
        if ((nbhLabel == 0) || (nbhLabel == label)) {
          // label 0 can be encountered in
          // padding lines.
          continue;
        }

        const int x2 = x + distanceData[nbhOffset].x();
        const int y2 = y + distanceData[nbhOffset].y();
        const int dx = x1 - x2;
        const int dy = y1 - y2;
        const uint32_t sqdist = dx * dx + dy * dy;

        updateDistance(conns, label, nbhLabel, sqdist);
      }
    }
  }
}  // voronoiDistances

void despeckleImpl(BinaryImage& image,
                   [[maybe_unused]] const Dpi& dpi,
                   const Settings& settings,
                   const TaskStatus& status,
                   DebugImages* const dbg) {
  ConnectivityMap cmap(image, Connectivity::CONN8);
  if (cmap.maxLabel() == 0) {
    // Completely white image?
    return;
  }

  status.throwIfCancelled();

  std::vector<Component> components(cmap.maxLabel() + 1);
  std::vector<BoundingBox> boundingBoxes(cmap.maxLabel() + 1);

  const int width = image.width();
  const int height = image.height();

  uint32_t* const cmapData = cmap.data();

  // Count the number of pixels and a bounding rect of each component.
  uint32_t* cmapLine = cmapData;
  const int cmapStride = cmap.stride();
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const uint32_t label = cmapLine[x];
      components[label].incrementPixels();
      boundingBoxes[label].extend(x, y);
    }
    cmapLine += cmapStride;
  }

  status.throwIfCancelled();

  // Unify big components into one.
  std::vector<uint32_t> remappingTable(components.size());
  uint32_t unifiedBigComponent = 0;
  uint32_t nextAvailComponent = 1;
  for (uint32_t label = 1; label <= cmap.maxLabel(); ++label) {
    if ((boundingBoxes[label].width() < settings.bigObjectThreshold)
        && (boundingBoxes[label].height() < settings.bigObjectThreshold)) {
      components[nextAvailComponent] = components[label];
      remappingTable[label] = nextAvailComponent;
      ++nextAvailComponent;
    } else {
      if (unifiedBigComponent == 0) {
        unifiedBigComponent = nextAvailComponent;
        ++nextAvailComponent;
        components[unifiedBigComponent] = components[label];
        // Set numPixels to a large value so that canBeAttachedTo()
        // always allows attaching to any such component.
        components[unifiedBigComponent].setNumPixels(static_cast<uint32_t>(width) * static_cast<uint32_t>(height));
      }
      remappingTable[label] = unifiedBigComponent;
    }
  }
  components.resize(nextAvailComponent);
  std::vector<BoundingBox>().swap(boundingBoxes);  // We don't need them any more.
  status.throwIfCancelled();

  const uint32_t maxLabel = nextAvailComponent - 1;
  // Remapping individual pixels.
  cmapLine = cmapData;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      cmapLine[x] = remappingTable[cmapLine[x]];
    }
    cmapLine += cmapStride;
  }
  if (dbg) {
    dbg->add(cmap.visualized(), "big_components_unified");
  }

  status.throwIfCancelled();
  // Build a Voronoi diagram.
  std::vector<Distance> distanceMatrix;
  voronoi(cmap, distanceMatrix);
  if (dbg) {
    dbg->add(cmap.visualized(), "voronoi");
  }

  status.throwIfCancelled();

  Distance* const distanceData = &distanceMatrix[0] + width + 3;

  // Now build a bidirectional map of distances between neighboring
  // connected components.

  using Connections = std::unordered_map<Connection, uint32_t, Connection::hash>;  // conn -> sqdist
  Connections conns;

  voronoiDistances(cmap, distanceMatrix, conns);

  status.throwIfCancelled();

  // Tag connected components with ANCHORED_TO_BIG or ANCHORED_TO_SMALL.
  for (const Connections::value_type& pair : conns) {
    const Connection conn(pair.first);
    const uint32_t sqdist = pair.second;
    Component& comp1 = components[conn.lesserLabel()];
    Component& comp2 = components[conn.greaterLabel()];
    tagSourceComponent(comp1, comp2, sqdist, settings);
    tagSourceComponent(comp2, comp1, sqdist, settings);
  }

  // Prevent it from growing when we compute the Voronoi diagram
  // the second time.
  components[unifiedBigComponent].setAnchoredToBig();

  bool haveAnchoredToSmallButNotBig = false;
  for (const Component& comp : components) {
    if (comp.anchoredToSmallButNotBig()) {
      haveAnchoredToSmallButNotBig = true;
      break;
    }
  }

  if (haveAnchoredToSmallButNotBig) {
    status.throwIfCancelled();

    // Give such components a second chance.  Maybe they do have
    // big neighbors, but Voronoi regions from a smaller ones
    // block the path to the bigger ones.

    const Distance zeroDistance(Distance::zero());
    const Distance specialDistance(Distance::special());
    for (int y = 0, offset = 0; y < height; ++y, offset += 2) {
      for (int x = 0; x < width; ++x, ++offset) {
        const uint32_t label = cmapData[offset];
        assert(label != 0);

        const Component& comp = components[label];
        if (!comp.anchoredToSmallButNotBig()) {
          if (distanceData[offset] == zeroDistance) {
            // Prevent this region from growing
            // and from being taken over by another
            // by another region.
            distanceData[offset] = specialDistance;
          } else {
            // Allow this region to be taken over by others.
            // Note: x + 1 here is equivalent to x
            // in voronoi() or voronoiSpecial().
            distanceData[offset].reset(x + 1);
          }
        }
      }
    }

    status.throwIfCancelled();

    // Calculate the Voronoi diagram again, but this time
    // treat pixels with a special distance in such a way
    // to prevent them from spreading but also preventing
    // them from being overwritten.
    voronoiSpecial(cmap, distanceMatrix, specialDistance);
    if (dbg) {
      dbg->add(cmap.visualized(), "voronoi_special");
    }

    status.throwIfCancelled();

    // We've got new connections.  Add them to the map.
    voronoiDistances(cmap, distanceMatrix, conns);
  }

  status.throwIfCancelled();

  // Clear the distance matrix.
  std::vector<Distance>().swap(distanceMatrix);

  // Remove tags from components.
  for (Component& comp : components) {
    comp.clearTags();
  }
  // Build a directional connection map and only include
  // good connections, that is those with a small enough
  // distance.
  // While at it, clear the bidirectional connection map.
  std::vector<TargetSourceConn> targetSource;
  while (!conns.empty()) {
    const auto it(conns.begin());
    const uint32_t label1 = it->first.lesserLabel();
    const uint32_t label2 = it->first.greaterLabel();
    const uint32_t sqdist = it->second;
    const Component& comp1 = components[label1];
    const Component& comp2 = components[label2];
    if (canBeAttachedTo(comp1, comp2, sqdist, settings)) {
      targetSource.emplace_back(label2, label1);
    }
    if (canBeAttachedTo(comp2, comp1, sqdist, settings)) {
      targetSource.emplace_back(label1, label2);
    }
    conns.erase(it);
  }

  std::ranges::sort(targetSource);

  status.throwIfCancelled();

  // Create an index for quick access to a group of connections
  // with a specified target.
  std::vector<size_t> targetSourceIdx;
  const size_t numTargetSources = targetSource.size();
  uint32_t prevLabel = uint32_t{ 0 } - 1;
  for (size_t i = 0; i < numTargetSources; ++i) {
    const TargetSourceConn& conn = targetSource[i];
    assert(conn.target() != 0);
    for (; prevLabel != conn.target(); ++prevLabel) {
      targetSourceIdx.push_back(i);
    }
    assert(targetSourceIdx.size() - 1 == conn.target());
  }
  for (auto label = static_cast<uint32_t>(targetSourceIdx.size()); label <= maxLabel; ++label) {
    targetSourceIdx.push_back(numTargetSources);
  }
  // Labels of components that are to be retained.
  FastQueue<uint32_t> okLabels;
  okLabels.push(unifiedBigComponent);

  while (!okLabels.empty()) {
    const uint32_t label = okLabels.front();
    okLabels.pop();

    Component& comp = components[label];
    if (comp.anchoredToBig()) {
      continue;
    }

    comp.setAnchoredToBig();

    size_t idx = targetSourceIdx[label];
    while (idx < numTargetSources && targetSource[idx].target() == label) {
      okLabels.push(targetSource[idx].source());
      ++idx;
    }
  }

  status.throwIfCancelled();
  // Remove unmarked components from the binary image.
  const uint32_t msb = uint32_t{ 1 } << kBitsPerWordMask;
  uint32_t* imageLine = image.data();
  const int imageStride = image.wordsPerLine();
  cmapLine = cmapData;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (!components[cmapLine[x]].anchoredToBig()) {
        const auto ux = static_cast<unsigned int>(x);
        imageLine[ux >> kBitsPerWordShift] &= ~(msb >> (ux & kBitsPerWordMask));
      }
    }
    imageLine += imageStride;
    cmapLine += cmapStride;
  }
}
}  // namespace

BinaryImage Despeckle::despeckle(const BinaryImage& src,
                                 const Dpi& dpi,
                                 const Level level,
                                 const TaskStatus& status,
                                 DebugImages* const dbg) {
  BinaryImage dst(src);
  despeckleInPlace(dst, dpi, level, status, dbg);
  return dst;
}

void Despeckle::despeckleInPlace(BinaryImage& image,
                                 const Dpi& dpi,
                                 const Level level,
                                 const TaskStatus& status,
                                 DebugImages* const dbg) {
  const Settings settings = Settings::get(level, dpi);
  despeckleImpl(image, dpi, settings, status, dbg);
}

imageproc::BinaryImage Despeckle::despeckle(const imageproc::BinaryImage& src,
                                            const Dpi& dpi,
                                            const double level,
                                            const TaskStatus& status,
                                            DebugImages* dbg) {
  BinaryImage dst(src);
  despeckleInPlace(dst, dpi, level, status, dbg);
  return dst;
}

void Despeckle::despeckleInPlace(imageproc::BinaryImage& image,
                                 const Dpi& dpi,
                                 const double level,
                                 const TaskStatus& status,
                                 DebugImages* dbg) {
  const Settings settings = Settings::get(level, dpi);
  despeckleImpl(image, dpi, settings, status, dbg);
}
// Despeckle::despeckleInPlace
