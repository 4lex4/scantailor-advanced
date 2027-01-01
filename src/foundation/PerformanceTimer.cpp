// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PerformanceTimer.h"

#include <QDebug>
#include <QtLogging>

#include <ctime>

void PerformanceTimer::print(const char* prefix) {
  constexpr double kSecThreshold = 10.0;
  constexpr double kMsecThreshold = 0.01;
  constexpr double kMsecPerSec = 1000.0;
  constexpr double kUsecPerSec = 1000000.0;

  const clock_t now = clock();
  const double sec = static_cast<double>(now - m_start) / CLOCKS_PER_SEC;
  if (sec > kSecThreshold) {
    qDebug() << prefix << static_cast<long>(sec) << " sec";
  } else if (sec > kMsecThreshold) {
    qDebug() << prefix << static_cast<long>(sec * kMsecPerSec) << " msec";
  } else {
    qDebug() << prefix << static_cast<long>(sec * kUsecPerSec) << " usec";
  }
}
