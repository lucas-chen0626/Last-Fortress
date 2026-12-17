#pragma once

namespace config {
constexpr int columns = 96, rows = 96;
constexpr int width = 1280, height = 720;
constexpr double hz = 60;
constexpr double groundYScale=.8; // Ground projection only. Upright sprites retain their aspect ratio.
static_assert(groundYScale>0 && groundYScale<=1);
constexpr int maxQueuedOrders = 32; // Per unit, excluding the active order.

// Camera tuning: world units/second, screen pixels, and pixels/world unit.
constexpr double scrollSpeed = 16;
constexpr double dragSensitivity = 1.0; // Screen travel per pixel of mouse motion.
constexpr double initialScale = 32;
constexpr double minScale = 8, maxScale = 96, zoomStep = 1.25;
constexpr int edgePixels = 100;
// Local wandering. Each cycle moves, then rests until the next turn.
// [平衡] 遊蕩｜半徑（格）、移動與方向更新時間（秒）、卡住等待（秒）、相對模板移速倍率。
constexpr double wanderRadius=5, wanderMoveSeconds=1.5, wanderTurnSeconds=2.25;
constexpr double wanderStallSeconds=0.3, wanderSpeedScale=0.5;
static_assert(wanderRadius>0 && wanderMoveSeconds>0 && wanderTurnSeconds>=wanderMoveSeconds &&
              wanderStallSeconds>0 && wanderSpeedScale>0);
// Local movement tuning, in world units and seconds.
// [平衡] 移動與推擠｜導航間距（格）、不可達緩衝與停滯時間（秒）。下方 pushPasses 是迭代次數，maxPushStep 是每 Tick 推擠位移上限（格）。
constexpr double navSpacing=0.5, flowGraceSeconds=2.0, flowStallSeconds=2.0;
constexpr int pushPasses = 2, escapeDirections = 16, escapeSteps = 24;
constexpr double pushSpeed = 4, maxPushStep = 0.125, escapeSpacing = 0.25;
// [平衡] 開關門｜玩家前方扇形距離（格）與總角度（度）。下方為開門排斥範圍與步長（格）。
constexpr double gateReach=4, gateAngleDegrees=90; // Player center, full sector angle.
constexpr double gatePulseRange = 1.0, gatePulseStep = 0.125;
}
