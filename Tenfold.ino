//• Hardware: Arduino Mega 2560 + Gameduino 3 (480x272, FT81x GPU, GD2 library).
//• Purpose: Live hardware conductivity monitor with 10 draggable resistor-color nodes, MST/diode simplification, and touch-to-illuminate LED drive.
//• Constraints solved: Total Display List stays well under 8 KB even with 45 diodes; no overlapping BITMAPS quads.

#include <SPI.h>
#include <GD2.h>
#include <math.h>

const int SCREEN_W = 480;
const int SCREEN_H = 272;
const int RADIUS_PX = 13;

// Hardware Probe Pins mapped to Nodes 0..9
const uint8_t PROBE_PINS[10] = { A10, A15, 49, 43, 37, 31, 25, 21, 19, 17 };
const uint8_t STRESS_TEST_PIN = 23; // Pull LOW to force all 45 edges unidirectional

// Resistor Palette (0-9) - 24-bit RGB
const uint32_t NODE_FILL[10] = {
  0x18181B, 0x78350F, 0xDC2626, 0xF97316, 0xFACC15,
  0x16A34A, 0x2563EB, 0x7C3AED, 0x64748B, 0xFFFFFF
};

const uint32_t NODE_TEXT[10] = {
  0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x0F172A, 0x0F172A,
  0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x0F172A
};

const uint32_t BG_COLOR     = 0xCBD5E1;
const uint32_t CASING_COLOR = 0x1E293B;

enum EdgeDir : uint8_t {
  EDGE_NONE   = 0,
  EDGE_A_TO_B = 1,
  EDGE_B_TO_A = 2,
  EDGE_BOTH   = 3
};

struct Node {
  int16_t x;
  int16_t y;
};

Node nodes[10];
EdgeDir edgeState[45] = { EDGE_NONE };

int8_t draggedNode = -1;
int16_t dragOffsetX = 0;
int16_t dragOffsetY = 0;
bool prevTouch = false;

// Touch-to-illuminate state
int8_t activeDiodeEdge = -1;
int8_t activeAnode     = -1;
int8_t activeCathode   = -1;

float getDiodeT(uint8_t edgeIdx) {
  return 0.40f + (edgeIdx % 5) * 0.05f; // Staggers diodes at 40%, 45%, 50%, 55%, 60%
}

void releaseAllProbes() {
  for (uint8_t i = 0; i < 10; i++) {
    pinMode(PROBE_PINS[i], INPUT_PULLUP);
  }
}

void initOvalNodes() {
  const float cx = 240.0f;
  const float cy = 136.0f;
  const float rx = 210.0f;
  const float ry = 116.0f;

  for (uint8_t i = 0; i < 10; i++) {
    float theta = (-0.8f * PI) + (i * (2.0f * PI / 10.0f));
    nodes[i].x = (int16_t)roundf(cx + rx * cosf(theta));
    nodes[i].y = (int16_t)roundf(cy + ry * sinf(theta));
  }
}

void setEdge(uint8_t a, uint8_t b, EdgeDir dir) {
  if (a == b || a > 9 || b > 9) return;
  if (a > b) {
    uint8_t t = a; a = b; b = t;
    if (dir == EDGE_A_TO_B) dir = EDGE_B_TO_A;
    else if (dir == EDGE_B_TO_A) dir = EDGE_A_TO_B;
  }
  uint8_t idx = (a * (19 - a)) / 2 + (b - a - 1);
  edgeState[idx] = dir;
}

int32_t nodeDistSq(uint8_t a, uint8_t b) {
  int32_t dx = nodes[a].x - nodes[b].x;
  int32_t dy = nodes[a].y - nodes[b].y;
  return dx * dx + dy * dy;
}

void scanContinuity() {
  // Check stress-test override (worst-case 45 unidirectional diodes)
  if (digitalRead(STRESS_TEST_PIN) == LOW) {
    for (uint8_t i = 0; i < 9; i++) {
      for (uint8_t j = i + 1; j < 10; j++) {
        setEdge(i, j, (EdgeDir)(((i + j) % 2) + 1));
      }
    }
    return;
  }

  releaseAllProbes();

  bool conduct[10][10] = { { false } };

  for (uint8_t drive = 0; drive < 10; drive++) {
    pinMode(PROBE_PINS[drive], OUTPUT);
    digitalWrite(PROBE_PINS[drive], LOW);
    delayMicroseconds(15);

    for (uint8_t sense = 0; sense < 10; sense++) {
      if (sense != drive) {
        conduct[drive][sense] = (digitalRead(PROBE_PINS[sense]) == LOW);
      }
    }

    pinMode(PROBE_PINS[drive], INPUT_PULLUP);
  }

  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      bool aToB = conduct[j][i];
      bool bToA = conduct[i][j];

      EdgeDir dir = EDGE_NONE;
      if (aToB && bToA) dir = EDGE_BOTH;
      else if (aToB)    dir = EDGE_A_TO_B;
      else if (bToA)    dir = EDGE_B_TO_A;

      setEdge(i, j, dir);
    }
  }
}

void simplifyGraph() {
  EdgeDir raw[45];
  for (uint8_t k = 0; k < 45; k++) {
    raw[k] = edgeState[k];
    edgeState[k] = EDGE_NONE;
  }

  uint8_t comp[10];
  for (uint8_t i = 0; i < 10; i++) comp[i] = i;

  auto findRoot = [&](uint8_t x) -> uint8_t {
    while (comp[x] != x) {
      comp[x] = comp[comp[x]];
      x = comp[x];
    }
    return x;
  };

  struct PairDist { uint8_t a, b; int32_t d2; };
  PairDist biPairs[45];
  uint8_t biCount = 0;

  uint8_t idx = 0;
  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      if (raw[idx++] == EDGE_BOTH) {
        biPairs[biCount++] = { i, j, nodeDistSq(i, j) };
      }
    }
  }

  for (uint8_t i = 1; i < biCount; i++) {
    PairDist key = biPairs[i];
    int8_t j = i - 1;
    while (j >= 0 && biPairs[j].d2 > key.d2) {
      biPairs[j + 1] = biPairs[j];
      j--;
    }
    biPairs[j + 1] = key;
  }

  for (uint8_t k = 0; k < biCount; k++) {
    uint8_t ra = findRoot(biPairs[k].a);
    uint8_t rb = findRoot(biPairs[k].b);
    if (ra != rb) {
      comp[ra] = rb;
      setEdge(biPairs[k].a, biPairs[k].b, EDGE_BOTH);
    }
  }

  for (uint8_t i = 0; i < 10; i++) comp[i] = findRoot(i);

  bool netDir[10][10] = { { false } };
  idx = 0;
  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      EdgeDir d = raw[idx++];
      uint8_t ci = comp[i], cj = comp[j];
      if (ci == cj) continue;
      if (d == EDGE_A_TO_B) netDir[ci][cj] = true;
      else if (d == EDGE_B_TO_A) netDir[cj][ci] = true;
    }
  }

  bool netReduced[10][10];
  for (uint8_t a = 0; a < 10; a++) {
    for (uint8_t b = 0; b < 10; b++) {
      netReduced[a][b] = netDir[a][b];
    }
  }
  for (uint8_t m = 0; m < 10; m++) {
    for (uint8_t a = 0; a < 10; a++) {
      if (!netDir[a][m]) continue;
      for (uint8_t b = 0; b < 10; b++) {
        if (netDir[m][b]) netReduced[a][b] = false;
      }
    }
  }

  for (uint8_t cA = 0; cA < 10; cA++) {
    for (uint8_t cB = 0; cB < 10; cB++) {
      if (!netReduced[cA][cB]) continue;

      int32_t bestD2 = 0x7FFFFFFFL;
      uint8_t bestU = 255, bestV = 255;

      for (uint8_t u = 0; u < 10; u++) {
        if (comp[u] != cA) continue;
        for (uint8_t v = 0; v < 10; v++) {
          if (comp[v] != cB) continue;
          int32_t d2 = nodeDistSq(u, v);
          if (d2 < bestD2) {
            bestD2 = d2;
            bestU = u;
            bestV = v;
          }
        }
      }

      if (bestU != 255) {
        setEdge(bestU, bestV, EDGE_A_TO_B);
      }
    }
  }
}

void illuminateActiveDiode() {
  for (uint8_t i = 0; i < 10; i++) {
    if (i == activeAnode) {
      pinMode(PROBE_PINS[i], OUTPUT);
      digitalWrite(PROBE_PINS[i], HIGH);
    } else if (i == activeCathode) {
      pinMode(PROBE_PINS[i], OUTPUT);
      digitalWrite(PROBE_PINS[i], LOW);
    } else {
      pinMode(PROBE_PINS[i], INPUT_PULLUP);
    }
  }
}

void handleTouch() {
  GD.get_inputs();
  bool touching = (GD.inputs.touching != 0) && (GD.inputs.x >= 0) && (GD.inputs.y >= 0);

  if (touching) {
    int16_t tx = GD.inputs.x;
    int16_t ty = GD.inputs.y;

    if (!prevTouch) {
      activeDiodeEdge = -1;
      activeAnode     = -1;
      activeCathode   = -1;
      draggedNode     = -1;

      if (tx >= (SCREEN_W - 48) && ty >= (SCREEN_H - 24)) {
        initOvalNodes();
      } else {
        // 1. Check if touch landed on any visible diode symbol first (18px hit radius)
        int32_t bestDiodeDistSq = 18L * 18L;
        uint8_t idx = 0;
        for (uint8_t i = 0; i < 9; i++) {
          for (uint8_t j = i + 1; j < 10; j++) {
            EdgeDir dir = edgeState[idx];
            if (dir == EDGE_A_TO_B || dir == EDGE_B_TO_A) {
              uint8_t a = (dir == EDGE_A_TO_B) ? i : j;
              uint8_t b = (dir == EDGE_A_TO_B) ? j : i;
              float dx = (float)(nodes[b].x - nodes[a].x);
              float dy = (float)(nodes[b].y - nodes[a].y);
              if (dx * dx + dy * dy >= 144.0f) {
                float tPos = getDiodeT(idx);
                int16_t mx = (int16_t)(nodes[a].x + dx * tPos);
                int16_t my = (int16_t)(nodes[a].y + dy * tPos);
                int32_t ddx = tx - mx;
                int32_t ddy = ty - my;
                int32_t d2 = ddx * ddx + ddy * ddy;
                if (d2 <= bestDiodeDistSq) {
                  bestDiodeDistSq = d2;
                  activeDiodeEdge = idx;
                  activeAnode     = a;
                  activeCathode   = b;
                }
              }
            }
            idx++;
          }
        }

        // 2. Otherwise check if touch landed on one of the 10 nodes to drag it
        if (activeDiodeEdge < 0) {
          int32_t bestDistSq = 22L * 22L;
          for (uint8_t i = 0; i < 10; i++) {
            int32_t dx = tx - nodes[i].x;
            int32_t dy = ty - nodes[i].y;
            int32_t d2 = dx * dx + dy * dy;
            if (d2 <= bestDistSq) {
              bestDistSq = d2;
              draggedNode = i;
              dragOffsetX = nodes[i].x - tx;
              dragOffsetY = nodes[i].y - ty;
            }
          }
        }
      }
    } else if (draggedNode >= 0) {
      int16_t nx = tx + dragOffsetX;
      int16_t ny = ty + dragOffsetY;
      nodes[draggedNode].x = constrain(nx, RADIUS_PX + 3, SCREEN_W - RADIUS_PX - 3);
      nodes[draggedNode].y = constrain(ny, RADIUS_PX + 3, SCREEN_H - RADIUS_PX - 3);
    }
  } else {
    draggedNode     = -1;
    activeDiodeEdge = -1;
    activeAnode     = -1;
    activeCathode   = -1;
  }

  prevTouch = touching;
}

uint32_t lerpColor(uint32_t c1, uint32_t c2, float t) {
  uint8_t r1 = (c1 >> 16) & 0xFF, g1 = (c1 >> 8) & 0xFF, b1 = c1 & 0xFF;
  uint8_t r2 = (c2 >> 16) & 0xFF, g2 = (c2 >> 8) & 0xFF, b2 = c2 & 0xFF;
  uint8_t r = r1 + (int)((r2 - r1) * t);
  uint8_t g = g1 + (int)((g2 - g1) * t);
  uint8_t b = b1 + (int)((b2 - b1) * t);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

void drawGraph() {
  GD.ClearColorRGB(BG_COLOR);
  GD.Clear(1, 1, 1);

  // ---------------------------------------------------------
  // PASS 0: Glowing Halo Behind Actively Pressed Diode (if any)
  // ---------------------------------------------------------
  if (activeDiodeEdge >= 0 && activeAnode >= 0 && activeCathode >= 0) {
    float dx = (float)(nodes[activeCathode].x - nodes[activeAnode].x);
    float dy = (float)(nodes[activeCathode].y - nodes[activeAnode].y);
    float tPos = getDiodeT((uint8_t)activeDiodeEdge);
    int16_t mx = (int16_t)((nodes[activeAnode].x + dx * tPos) * 16.0f);
    int16_t my = (int16_t)((nodes[activeAnode].y + dy * tPos) * 16.0f);

    GD.Begin(POINTS);
    GD.ColorRGB(0xFEF08A); // Warm illuminated LED glow halo
    GD.PointSize(16 * 16);
    GD.Vertex2f(mx, my);
  }

  // ---------------------------------------------------------
  // PASS 1: Dark Casing Underlay (Wires + Staggered Diodes)
  // ---------------------------------------------------------
  GD.ColorRGB(CASING_COLOR);
  GD.Begin(LINES);

  // 1a. Slim 4px dark casing along every active wire
  GD.LineWidth(32);
  uint8_t idx = 0;
  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      if (edgeState[idx++] != EDGE_NONE) {
        GD.Vertex2f(nodes[i].x * 16, nodes[i].y * 16);
        GD.Vertex2f(nodes[j].x * 16, nodes[j].y * 16);
      }
    }
  }

  // 1b. Tight 5px dark casing around each directional diode (outline + cathode only)
  GD.LineWidth(40);
  idx = 0;
  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      EdgeDir dir = edgeState[idx];
      if (dir == EDGE_A_TO_B || dir == EDGE_B_TO_A) {
        int x1 = nodes[i].x, y1 = nodes[i].y;
        int x2 = nodes[j].x, y2 = nodes[j].y;
        if (dir == EDGE_B_TO_A) {
          int tx = x1; x1 = x2; x2 = tx;
          int ty = y1; y1 = y2; y2 = ty;
        }
        float dx = (float)(x2 - x1), dy = (float)(y2 - y1);
        float len = sqrtf(dx * dx + dy * dy);
        if (len >= 12.0f) {
          float tPos = getDiodeT(idx);
          float mx = x1 + dx * tPos, my = y1 + dy * tPos;
          float ux = dx / len, uy = dy / len;
          float nx = -uy, ny = ux;
          float bx = mx - ux * 5.0f, by = my - uy * 5.0f;
          float tx = mx + ux * 5.0f, ty = my + uy * 5.0f;

          int16_t bTopX = (int16_t)((bx + nx * 5.5f) * 16.0f);
          int16_t bTopY = (int16_t)((by + ny * 5.5f) * 16.0f);
          int16_t bBotX = (int16_t)((bx - nx * 5.5f) * 16.0f);
          int16_t bBotY = (int16_t)((by - ny * 5.5f) * 16.0f);
          int16_t tipX  = (int16_t)(tx * 16.0f);
          int16_t tipY  = (int16_t)(ty * 16.0f);
          int16_t cTopX = (int16_t)((tx + ux * 2.0f + nx * 5.5f) * 16.0f);
          int16_t cTopY = (int16_t)((ty + uy * 2.0f + ny * 5.5f) * 16.0f);
          int16_t cBotX = (int16_t)((tx + ux * 2.0f - nx * 5.5f) * 16.0f);
          int16_t cBotY = (int16_t)((ty + uy * 2.0f - ny * 5.5f) * 16.0f);

          GD.Vertex2f(bTopX, bTopY); GD.Vertex2f(bBotX, bBotY);
          GD.Vertex2f(bBotX, bBotY); GD.Vertex2f(tipX,  tipY);
          GD.Vertex2f(tipX,  tipY);  GD.Vertex2f(bTopX, bTopY);
          GD.Vertex2f(cTopX, cTopY); GD.Vertex2f(cBotX, cBotY);
        }
      }
      idx++;
    }
  }

  // ---------------------------------------------------------
  // PASS 2a: Colored 4-Segment Gradient Wires (Single Batch)
  // ---------------------------------------------------------
  GD.LineWidth(16);
  GD.Begin(LINES);
  idx = 0;

  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      EdgeDir dir = edgeState[idx++];
      if (dir == EDGE_NONE) continue;

      int x1 = nodes[i].x, y1 = nodes[i].y;
      int x2 = nodes[j].x, y2 = nodes[j].y;
      uint32_t c1 = NODE_FILL[i], c2 = NODE_FILL[j];

      if (dir == EDGE_B_TO_A) {
        int tx = x1; x1 = x2; x2 = tx;
        int ty = y1; y1 = y2; y2 = ty;
        uint32_t tc = c1; c1 = c2; c2 = tc;
      }

      float dx = (float)(x2 - x1), dy = (float)(y2 - y1);

      for (int step = 0; step < 4; step++) {
        float t0 = step * 0.25f;
        float t1 = (step + 1) * 0.25f;
        GD.ColorRGB(lerpColor(c1, c2, (t0 + t1) * 0.5f));
        GD.Vertex2f((x1 + (int)(dx * t0)) * 16, (y1 + (int)(dy * t0)) * 16);
        GD.Vertex2f((x1 + (int)(dx * t1)) * 16, (y1 + (int)(dy * t1)) * 16);
      }
    }
  }

  // ---------------------------------------------------------
  // PASS 2b: Colored Diode Symbols (100% Solid, Batched)
  // ---------------------------------------------------------
  GD.LineWidth(20);
  GD.Begin(LINES);
  idx = 0;
  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      EdgeDir dir = edgeState[idx];
      if (dir == EDGE_A_TO_B || dir == EDGE_B_TO_A) {
        int x1 = nodes[i].x, y1 = nodes[i].y;
        int x2 = nodes[j].x, y2 = nodes[j].y;
        uint32_t c1 = NODE_FILL[i], c2 = NODE_FILL[j];
        if (dir == EDGE_B_TO_A) {
          int tx = x1; x1 = x2; x2 = tx;
          int ty = y1; y1 = y2; y2 = ty;
          uint32_t tc = c1; c1 = c2; c2 = tc;
        }
        float dx = (float)(x2 - x1), dy = (float)(y2 - y1);
        float len = sqrtf(dx * dx + dy * dy);
        if (len >= 12.0f) {
          float tPos = getDiodeT(idx);
          float mx = x1 + dx * tPos, my = y1 + dy * tPos;
          float ux = dx / len, uy = dy / len;
          float nx = -uy, ny = ux;
          float bx = mx - ux * 5.0f, by = my - uy * 5.0f;
          float tx = mx + ux * 5.0f, ty = my + uy * 5.0f;
          float cx = bx + ux * 1.6f, cy = by + uy * 1.6f;

          int16_t bTopX = (int16_t)((bx + nx * 5.5f) * 16.0f);
          int16_t bTopY = (int16_t)((by + ny * 5.5f) * 16.0f);
          int16_t bBotX = (int16_t)((bx - nx * 5.5f) * 16.0f);
          int16_t bBotY = (int16_t)((by - ny * 5.5f) * 16.0f);
          int16_t tipX  = (int16_t)(tx * 16.0f);
          int16_t tipY  = (int16_t)(ty * 16.0f);
          int16_t rTopX = (int16_t)((cx + nx * 3.8f) * 16.0f);
          int16_t rTopY = (int16_t)((cy + ny * 3.8f) * 16.0f);
          int16_t rBotX = (int16_t)((cx - nx * 3.8f) * 16.0f);
          int16_t rBotY = (int16_t)((cy - ny * 3.8f) * 16.0f);
          int16_t cTopX = (int16_t)((tx + ux * 2.0f + nx * 5.5f) * 16.0f);
          int16_t cTopY = (int16_t)((ty + uy * 2.0f + ny * 5.5f) * 16.0f);
          int16_t cBotX = (int16_t)((tx + ux * 2.0f - nx * 5.5f) * 16.0f);
          int16_t cBotY = (int16_t)((ty + uy * 2.0f - ny * 5.5f) * 16.0f);

          GD.ColorRGB(lerpColor(c1, c2, tPos));
          GD.Vertex2f(bTopX, bTopY); GD.Vertex2f(bBotX, bBotY);
          GD.Vertex2f(bBotX, bBotY); GD.Vertex2f(tipX,  tipY);
          GD.Vertex2f(tipX,  tipY);  GD.Vertex2f(bTopX, bTopY);
          GD.Vertex2f(rTopX, rTopY); GD.Vertex2f(rBotX, rBotY);
          GD.Vertex2f(cTopX, cTopY); GD.Vertex2f(cBotX, cBotY);
        }
      }
      idx++;
    }
  }

  GD.Begin(POINTS);
  idx = 0;
  for (uint8_t i = 0; i < 9; i++) {
    for (uint8_t j = i + 1; j < 10; j++) {
      EdgeDir dir = edgeState[idx];
      if (dir == EDGE_A_TO_B || dir == EDGE_B_TO_A) {
        int x1 = nodes[i].x, y1 = nodes[i].y;
        int x2 = nodes[j].x, y2 = nodes[j].y;
        uint32_t c1 = NODE_FILL[i], c2 = NODE_FILL[j];
        if (dir == EDGE_B_TO_A) {
          int tx = x1; x1 = x2; x2 = tx;
          int ty = y1; y1 = y2; y2 = ty;
          uint32_t tc = c1; c1 = c2; c2 = tc;
        }
        float dx = (float)(x2 - x1), dy = (float)(y2 - y1);
        float len = sqrtf(dx * dx + dy * dy);
        if (len >= 12.0f) {
          float tPos = getDiodeT(idx);
          float mx = x1 + dx * tPos, my = y1 + dy * tPos;
          float ux = dx / len, uy = dy / len;

          GD.ColorRGB(lerpColor(c1, c2, tPos));
          GD.PointSize(54);
          GD.Vertex2f((int16_t)((mx - ux * 2.1f) * 16.0f), (int16_t)((my - uy * 2.1f) * 16.0f));
          GD.PointSize(36);
          GD.Vertex2f((int16_t)((mx + ux * 0.8f) * 16.0f), (int16_t)((my + uy * 0.8f) * 16.0f));
        }
      }
      idx++;
    }
  }

  // ---------------------------------------------------------
  // PASS 3: Draw the 10 Draggable Resistor Circles
  // ---------------------------------------------------------
  GD.Begin(POINTS);
  GD.ColorRGB(CASING_COLOR);
  GD.PointSize((RADIUS_PX + 2) * 16);
  for (uint8_t i = 0; i < 10; i++) {
    GD.Vertex2f(nodes[i].x * 16, nodes[i].y * 16);
  }

  GD.PointSize(RADIUS_PX * 16);
  for (uint8_t i = 0; i < 10; i++) {
    GD.ColorRGB(NODE_FILL[i]);
    GD.Vertex2f(nodes[i].x * 16, nodes[i].y * 16);
  }

  for (uint8_t i = 0; i < 10; i++) {
    GD.ColorRGB(NODE_TEXT[i]);
    char buf[2] = { (char)('0' + i), ' ' };
    GD.cmd_text(nodes[i].x, nodes[i].y, 26, OPT_CENTER, buf);
  }

  // ---------------------------------------------------------
  // PASS 4: Small Corner Reset Button
  // ---------------------------------------------------------
  GD.ColorRGB(0xFFFFFF);
  GD.cmd_fgcolor(0x334155);
  GD.cmd_button(SCREEN_W - 46, SCREEN_H - 22, 42, 18, 26, OPT_FLAT, "Reset");

  GD.swap();
}

void setup() {
  pinMode(STRESS_TEST_PIN, INPUT_PULLUP);
  releaseAllProbes();

  GD.begin(~GD_STORAGE);
  GD.cmd_setrotate(0);

  initOvalNodes();
}

void loop() {
  handleTouch();

  if (activeDiodeEdge >= 0) {
    // Pause continuity scan and energize the pressed diode's anode HIGH / cathode LOW
    illuminateActiveDiode();
  } else {
    scanContinuity();
    if (digitalRead(STRESS_TEST_PIN) != LOW) {
      simplifyGraph();
    }
  }

  drawGraph();
}
