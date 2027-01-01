#pragma once

#include <math.h>
#include <stddef.h>

struct TouchPoint {
  float x, y;
};

struct TouchCalibration {
  float xx, xy, x0, yx, yy, y0;

  TouchPoint map(TouchPoint raw) const {
    return {xx * raw.x + xy * raw.y + x0, yx * raw.x + yy * raw.y + y0};
  }

  bool valid() const {
    const float det = fabsf(xx * yy - xy * yx);
    return det > 0.00001f && det < 0.25f &&
        fabsf(xx) < 1 && fabsf(xy) < 1 && fabsf(yx) < 1 && fabsf(yy) < 1 &&
        fabsf(x0) < 8192 && fabsf(y0) < 8192;
  }
};

inline bool fitTouchCalibration(const TouchPoint (&raw)[5], const TouchPoint (&screen)[5],
                                TouchCalibration &out) {
  // Fit the four corners; keep the center as an independent accuracy check.
  TouchPoint rawMean{}, screenMean{};
  for (size_t i = 0; i < 4; ++i) {
    rawMean.x += raw[i].x / 4;
    rawMean.y += raw[i].y / 4;
    screenMean.x += screen[i].x / 4;
    screenMean.y += screen[i].y / 4;
  }

  float uu = 0, uv = 0, vv = 0, ux = 0, vx = 0, uy = 0, vy = 0;
  for (size_t i = 0; i < 4; ++i) {
    const float u = raw[i].x - rawMean.x;
    const float v = raw[i].y - rawMean.y;
    const float x = screen[i].x - screenMean.x;
    const float y = screen[i].y - screenMean.y;
    uu += u * u;
    uv += u * v;
    vv += v * v;
    ux += u * x;
    vx += v * x;
    uy += u * y;
    vy += v * y;
  }
  const float det = uu * vv - uv * uv;
  if (!(det > 0.01f * uu * vv)) return false;

  TouchCalibration fit{(vv * ux - uv * vx) / det, (uu * vx - uv * ux) / det, 0,
                       (vv * uy - uv * vy) / det, (uu * vy - uv * uy) / det, 0};
  fit.x0 = screenMean.x - fit.xx * rawMean.x - fit.xy * rawMean.y;
  fit.y0 = screenMean.y - fit.yx * rawMean.x - fit.yy * rawMean.y;
  if (!fit.valid()) return false;

  for (size_t i = 0; i < 5; ++i) {
    const TouchPoint mapped = fit.map(raw[i]);
    const float dx = mapped.x - screen[i].x;
    const float dy = mapped.y - screen[i].y;
    if (!(dx * dx + dy * dy <= 12 * 12)) return false;
  }
  out = fit;
  return true;
}
