#pragma once

#include "audio.hpp"
#include "math_json.hpp"
#include "physics_fighter.hpp"
#include "raylib.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace ia {

inline Vector2 toRL(Vec2 v) { return {v.x, v.y}; }
inline Vec2 fromRL(Vector2 v) { return {v.x, v.y}; }

struct Spark {
    Vec2 pos{};
    Vec2 vel{};
    float life = 0.0f;
    float maxLife = 0.35f;
    float size = 2.0f;
    Color color{255, 220, 120, 255};
};

struct ShockRing {
    Vec2 pos{};
    float radius = 0.05f;
    float maxRadius = 0.55f;
    float life = 0.0f;
    float maxLife = 0.28f;
    Color color{100, 220, 255, 255};
};

struct FloatingCallout {
    Vec2 pos{};
    Vec2 vel{0.0f, -0.75f};
    std::string text;
    Color color{255, 255, 255, 255};
    float life = 0.0f;
    float maxLife = 0.85f;
};

#pragma pack(push, 1)
struct GhostHeader {
    char magic[4] = {'I', 'A', 'G', '1'};
    uint32_t version = 1;
    uint32_t levelId = 1;
    float clearTime = 0.0f;
    uint32_t count = 0;
};

struct GhostFrame {
    float t = 0.0f;
    float px = 0.0f, py = 0.0f;
    float hx = 0.0f, hy = 0.0f;
    float hrx = 0.0f, hry = 0.0f;
    float bladeAngle = 0.0f;
    uint8_t flags = 0; // bit0=halfSword, bit1=bracing
};
#pragma pack(pop)

enum class AppMode {
    MENU,
    PLAYING,
    PAUSED,
    RESULT
};

class GameEngine {
public:
    PhysicsWorld world{};
    SynthAudio audio{};
    std::vector<LevelDef> levels;
    int selectedLevel = 0;
    AppMode mode = AppMode::MENU;

    bool showHitboxes = false;
    bool showGhost = true;
    bool playerWon = false;
    std::string lastRank = "C";
    float runTime = 0.0f;
    float pbTime = 0.0f;
    float resultScore = 0.0f;
    bool newBest = false;

    void init() {
        audio.init();
        loadLevelsFromDisk();
        if (!levels.empty()) {
            startLevel(0, false);
        }
    }

    void shutdown() {
        audio.shutdown();
    }

    void startLevel(int idx, bool enterPlay = true) {
        if (levels.empty()) return;
        selectedLevel = ((idx % static_cast<int>(levels.size())) + static_cast<int>(levels.size())) % static_cast<int>(levels.size());
        world.loadLevel(levels[selectedLevel]);
        sparks_.clear();
        rings_.clear();
        callouts_.clear();
        curGhost_.clear();
        ghostSampleAccum_ = 0.0f;
        runTime = 0.0f;
        hitStop_ = 0.0f;
        shakeMag_ = 0.0f;
        slowMoTimer_ = 0.0f;
        newBest = false;
        loadGhostPB(levels[selectedLevel].id);
        if (enterPlay) mode = AppMode::PLAYING;
    }

    void update(float frameDt) {
        frameDt = clampf(frameDt, 0.0f, 0.05f);

        // Global toggles
        if (IsKeyPressed(KEY_H) || IsKeyPressed(KEY_F1)) {
            showHitboxes = !showHitboxes;
            audio.play(SynthAudio::UI_TICK, 0.45f, 1.15f);
        }
        if (IsKeyPressed(KEY_G)) {
            showGhost = !showGhost;
            audio.play(SynthAudio::UI_TICK, 0.45f, 0.95f);
        }
        if (IsKeyPressed(KEY_M)) {
            audio.toggleMute();
        }

        if (mode == AppMode::MENU) {
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
                startLevel(selectedLevel - 1, false);
                audio.play(SynthAudio::UI_TICK, 0.5f, 0.92f);
            }
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
                startLevel(selectedLevel + 1, false);
                audio.play(SynthAudio::UI_TICK, 0.5f, 1.08f);
            }
            for (int k = 0; k < 6 && k < static_cast<int>(levels.size()); ++k) {
                if (IsKeyPressed(KEY_ONE + k)) {
                    startLevel(k, false);
                    audio.play(SynthAudio::UI_TICK, 0.5f, 1.0f + k * 0.05f);
                }
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                startLevel(selectedLevel, true);
                audio.play(SynthAudio::UI_TICK, 0.7f, 1.25f);
            }
            updateCamera(frameDt);
            return;
        }

        if (IsKeyPressed(KEY_R)) {
            startLevel(selectedLevel, true);
            audio.play(SynthAudio::UI_TICK, 0.65f, 1.15f);
            return;
        }

        if (mode == AppMode::PAUSED) {
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) mode = AppMode::PLAYING;
            if (IsKeyPressed(KEY_BACKSPACE)) mode = AppMode::MENU;
            return;
        }

        if (mode == AppMode::RESULT) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                if (playerWon && selectedLevel + 1 < static_cast<int>(levels.size())) {
                    startLevel(selectedLevel + 1, true);
                } else {
                    startLevel(selectedLevel, true);
                }
            } else if (IsKeyPressed(KEY_ESCAPE)) {
                mode = AppMode::MENU;
            }
            updateEffects(frameDt);
            updateCamera(frameDt);
            return;
        }

        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
            mode = AppMode::PAUSED;
            return;
        }

        // Hit-stop freeze frames for crisp impact feel
        if (hitStop_ > 0.0f) {
            hitStop_ -= frameDt;
            updateEffects(frameDt * 0.25f);
            updateCamera(frameDt);
            return;
        }

        float timeScale = (slowMoTimer_ > 0.0f) ? 0.35f : 1.0f;
        if (slowMoTimer_ > 0.0f) slowMoTimer_ -= frameDt;
        float scaledDt = frameDt * timeScale;
        runTime += scaledDt;

        // Read player inputs and AI decisions once per render frame
        readPlayerInput();
        updateAI(scaledDt);

        // Fixed-timestep accumulator at 240 Hz
        world.clearFrameEvents();
        accum_ += scaledDt;
        int steps = 0;
        while (accum_ >= PhysicsWorld::FIXED_DT && steps < 12) {
            world.step(PhysicsWorld::FIXED_DT);
            accum_ -= PhysicsWorld::FIXED_DT;
            ++steps;
        }

        processEvents();
        recordGhostSample(scaledDt);
        updateEffects(frameDt);
        updateCamera(frameDt);

        // Check match resolution
        if (world.fighters[0].defeated || world.fighters[1].defeated) {
            playerWon = world.fighters[1].defeated && !world.fighters[0].defeated;
            finalizeMatch();
        }
    }

    void render() {
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        ClearBackground({11, 15, 23, 255});

        drawBackdropGradient(sw, sh);

        BeginMode2D(camera_);
        drawArena();
        drawPendulum();
        if (showGhost && mode == AppMode::PLAYING && !pbGhost_.empty()) {
            drawGhostSilhouette();
        }
        drawBladeTrail(world.fighters[1], {255, 146, 72, 255});
        drawBladeTrail(world.fighters[0], {76, 218, 255, 255});
        drawFighter(world.fighters[1], false);
        drawFighter(world.fighters[0], true);
        if (showHitboxes) {
            drawHitboxDebug(world.fighters[1]);
            drawHitboxDebug(world.fighters[0]);
            drawDebugContacts();
        }
        drawEffects();
        EndMode2D();

        drawHud(sw, sh);
        if (mode == AppMode::MENU) drawMenuOverlay(sw, sh);
        else if (mode == AppMode::PAUSED) drawPauseOverlay(sw, sh);
        else if (mode == AppMode::RESULT) drawResultOverlay(sw, sh);
    }

private:
    Rng rng_{0x2468ACE1u};
    Camera2D camera_{};
    float accum_ = 0.0f;
    float hitStop_ = 0.0f;
    float slowMoTimer_ = 0.0f;
    float shakeMag_ = 0.0f;
    Vec2 camTarget_{0.0f, -0.95f};
    float camZoom_ = 108.0f;

    std::vector<Spark> sparks_;
    std::vector<ShockRing> rings_;
    std::vector<FloatingCallout> callouts_;

    std::vector<GhostFrame> curGhost_;
    std::vector<GhostFrame> pbGhost_;
    float ghostSampleAccum_ = 0.0f;
    bool qToggleHalfSword_ = false;

    void loadLevelsFromDisk() {
        std::string raw;
        std::ifstream ifs("levels.json");
        if (ifs.is_open()) {
            std::ostringstream ss;
            ss << ifs.rdbuf();
            raw = ss.str();
        } else {
            raw = defaultLevelsJson();
            std::ofstream ofs("levels.json");
            if (ofs.is_open()) ofs << raw;
        }

        JsonValue root;
        std::string err;
        JsonParser parser(raw);
        if (!parser.parse(root, err) || !root.at("levels").isArr()) {
            raw = defaultLevelsJson();
            JsonParser fallback(raw);
            fallback.parse(root, err);
        }

        levels.clear();
        for (const auto& j : root.at("levels").arr()) {
            LevelDef d{};
            d.id = j.at("id").asInt(1);
            d.title = j.at("title").asStr("Trial");
            d.subtitle = j.at("subtitle").asStr("");
            d.opponent = j.at("opponent").asStr("Challenger");
            d.arenaHalfW = j.at("arena_half_w").asFloat(4.8f);
            d.stepHalfW = j.at("step_half_w").asFloat(0.0f);
            d.stepHeight = j.at("step_height").asFloat(0.0f);
            d.pendulum = j.at("pendulum").asBool(false);
            d.ringOutEnabled = j.at("ringout_enabled").asBool(true);
            d.enemyIntegrity = j.at("enemy_integrity").asFloat(100.0f);
            d.enemyPoise = j.at("enemy_poise").asFloat(100.0f);
            d.enemyBladeLen = j.at("enemy_blade_len").asFloat(1.0f);
            d.enemyPommelLen = j.at("enemy_pommel_len").asFloat(0.24f);
            d.enemyWeaponMass = j.at("enemy_weapon_mass").asFloat(1.6f);
            d.enemyWood = j.at("enemy_wood").asBool(false);
            d.enemyArmorFactor = j.at("enemy_armor_factor").asFloat(0.8f);
            d.aiReaction = j.at("ai_reaction").asFloat(0.28f);
            d.aiAggression = j.at("ai_aggression").asFloat(0.55f);
            d.aiFeintRate = j.at("ai_feint_rate").asFloat(0.25f);
            d.aiHalfSwordRate = j.at("ai_halfsword_rate").asFloat(0.25f);
            d.aiParrySkill = j.at("ai_parry_skill").asFloat(0.55f);
            d.parTime = j.at("par_time").asFloat(20.0f);
            d.rankS = j.at("rank_s").asFloat(12.0f);
            d.rankA = j.at("rank_a").asFloat(19.0f);
            d.rankB = j.at("rank_b").asFloat(29.0f);
            levels.push_back(d);
        }
    }

    static std::string ghostPath(int levelId) {
        return "pb_ghost_lvl" + std::to_string(levelId) + ".bin";
    }

    void loadGhostPB(int levelId) {
        pbGhost_.clear();
        pbTime = 0.0f;
        std::ifstream ifs(ghostPath(levelId), std::ios::binary);
        if (!ifs.is_open()) return;
        GhostHeader hdr{};
        ifs.read(reinterpret_cast<char*>(&hdr), sizeof(hdr));
        if (!ifs || hdr.magic[0] != 'I' || hdr.magic[1] != 'A' || hdr.magic[2] != 'G' || hdr.magic[3] != '1') return;
        if (hdr.count == 0 || hdr.count > 20000) return;
        pbGhost_.resize(hdr.count);
        ifs.read(reinterpret_cast<char*>(pbGhost_.data()), static_cast<std::streamsize>(hdr.count * sizeof(GhostFrame)));
        pbTime = hdr.clearTime;
    }

    void saveGhostPB(int levelId, float clearTime) {
        std::ofstream ofs(ghostPath(levelId), std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) return;
        GhostHeader hdr{};
        hdr.levelId = static_cast<uint32_t>(levelId);
        hdr.clearTime = clearTime;
        hdr.count = static_cast<uint32_t>(curGhost_.size());
        ofs.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
        if (!curGhost_.empty()) {
            ofs.write(reinterpret_cast<const char*>(curGhost_.data()), static_cast<std::streamsize>(curGhost_.size() * sizeof(GhostFrame)));
        }
    }

    void recordGhostSample(float dt) {
        ghostSampleAccum_ += dt;
        if (ghostSampleAccum_ < (1.0f / 30.0f)) return;
        ghostSampleAccum_ = 0.0f;
        const auto& p = world.fighters[0];
        GhostFrame gf{};
        gf.t = runTime;
        gf.px = p.nodes[PELVIS].pos.x;
        gf.py = p.nodes[PELVIS].pos.y;
        gf.hx = p.nodes[HEAD].pos.x;
        gf.hy = p.nodes[HEAD].pos.y;
        gf.hrx = p.nodes[HAND_R].pos.x;
        gf.hry = p.nodes[HAND_R].pos.y;
        gf.bladeAngle = p.weapon.angle;
        gf.flags = static_cast<uint8_t>((p.halfSword ? 1 : 0) | (p.bracing ? 2 : 0));
        curGhost_.push_back(gf);
    }

    void readPlayerInput() {
        auto& p = world.fighters[0];
        float move = 0.0f;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  move -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) move += 1.0f;
        p.moveInput = move;
        p.crouching = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
        p.bracing = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);

        if (IsKeyPressed(KEY_Q)) qToggleHalfSword_ = !qToggleHalfSword_;
        p.halfSword = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || qToggleHalfSword_;

        if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
            p.dashBufferTimer = 0.15f; // Input buffer for snappy lunges
        }

        Vector2 mw = GetScreenToWorld2D(GetMousePosition(), camera_);
        Vec2 mouseWorld = fromRL(mw);
        Vec2 shoulder = p.nodes[CHEST].pos;
        Vec2 aimVec = v2sub(mouseWorld, shoulder);
        float aimDist = v2len(aimVec);
        Vec2 aimDir = v2norm(aimVec, {static_cast<float>(p.facing), -0.15f});

        p.attacking = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        p.targetWeaponAngle = v2angle(aimDir);

        // Extend weapon hand forward aggressively during LMB strike / half-sword thrust
        float reach = p.halfSword ? 0.56f : (p.attacking ? 0.52f : 0.35f);
        if (aimDist < 0.25f) reach = 0.28f;
        p.targetHandOffset = v2mul(aimDir, reach);

        if (p.swingPeakSpeed > 10.5f && p.whooshCooldown <= 0.0f) {
            audio.play(SynthAudio::WHOOSH, clampf((p.swingPeakSpeed - 9.0f) / 16.0f, 0.22f, 0.65f), rng_.range(0.9f, 1.25f));
            p.whooshCooldown = 0.26f;
        }
    }

    void updateAI(float dt) {
        auto& ai = world.fighters[1];
        const auto& pl = world.fighters[0];
        if (ai.defeated) return;

        const auto& lvl = world.levels[0];
        (void)lvl;
        const auto& def = levels[selectedLevel];
        float dx = pl.nodes[PELVIS].pos.x - ai.nodes[PELVIS].pos.x;
        float dist = std::fabs(dx);
        float dirToPl = (dx >= 0.0f) ? 1.0f : -1.0f;

        ai.aiTimer -= dt;
        ai.aiFeintTimer = std::max(0.0f, ai.aiFeintTimer - dt);

        // React to incoming high-speed player blade with authentic forte parry
        bool incomingThreat = (pl.swingPeakSpeed > 6.8f && dist < 2.15f);
        if (incomingThreat && rng_.unit() < def.aiParrySkill * 0.22f && ai.aiMode != 5) {
            ai.aiMode = 5;
            ai.aiTimer = 0.24f;
        }

        if (ai.aiTimer <= 0.0f) {
            ai.aiTimer = def.aiReaction * rng_.range(0.7f, 1.35f);
            float idealRange = ai.weapon.bladeLen + 0.52f;
            float roll = rng_.unit();

            if (pl.staggerTimer > 0.12f || (pl.poise < 28.0f && dist < 2.4f)) {
                ai.aiMode = 4; // punish window!
            } else if (dist > idealRange + 0.45f) {
                ai.aiMode = 1; // close distance
            } else if (roll < def.aiFeintRate && dist < 2.1f) {
                ai.aiMode = 2; // feint wind-up -> low/gorget thrust!
                ai.aiFeintTimer = 0.20f;
            } else if (roll < def.aiAggression) {
                ai.aiMode = 4; // swing / pressure
            } else if (dist < 1.15f) {
                ai.aiMode = 3; // create spacing
            } else {
                ai.aiMode = 0; // neutral guard
            }

            ai.halfSword = (dist < 1.55f && rng_.unit() < def.aiHalfSwordRate);
            ai.bracing = (ai.aiMode == 5 || (ai.poise < 35.0f && incomingThreat));
            ai.crouching = (ai.aiMode == 2 && rng_.unit() < 0.35f);
        }

        float f = static_cast<float>(ai.facing);
        ai.moveInput = 0.0f;
        ai.attacking = false;

        if (ai.aiMode == 5) {
            // Mirror player's blade axis perpendicularly to catch the cut on forte
            ai.moveInput = -dirToPl * 0.25f;
            float plBlade = pl.weapon.angle;
            ai.aiTargetAngle = wrapAngle(plBlade + (f > 0 ? -1.45f : 1.45f));
            ai.targetHandOffset = {f * 0.34f, -0.18f};
            ai.bracing = true;
        } else if (ai.aiMode == 1) {
            ai.moveInput = dirToPl * 0.92f;
            ai.aiTargetAngle = (f > 0) ? -0.95f : (-PI_F + 0.95f);
            ai.targetHandOffset = {f * 0.32f, -0.22f};
        } else if (ai.aiMode == 2) {
            // Feint: raise high briefly, then whip straight toward gorget/visor
            ai.moveInput = dirToPl * 0.4f;
            if (ai.aiFeintTimer > 0.0f) {
                ai.aiTargetAngle = (f > 0) ? -1.75f : (-PI_F + 1.75f);
                ai.targetHandOffset = {f * 0.24f, -0.34f};
            } else {
                Vec2 gap = pl.nodes[CHEST].pos;
                gap.y -= 0.14f;
                Vec2 aim = v2norm(v2sub(gap, ai.nodes[CHEST].pos), {f, 0.0f});
                ai.aiTargetAngle = v2angle(aim);
                ai.targetHandOffset = v2mul(aim, 0.56f);
                ai.attacking = true;
                ai.halfSword = true;
            }
        } else if (ai.aiMode == 4) {
            ai.moveInput = (dist > ai.weapon.bladeLen + 0.25f) ? dirToPl * 0.85f : -dirToPl * 0.15f;
            // Alternate high diagonal cut vs precise half-sword thrust
            Vec2 tgt = pl.nodes[HEAD].pos;
            if (ai.halfSword) {
                tgt = v2lerp(pl.nodes[CHEST].pos, pl.nodes[HEAD].pos, 0.52f);
            } else {
                tgt.y += std::sin(runTime * 5.2f) * 0.26f;
            }
            Vec2 aim = v2norm(v2sub(tgt, ai.nodes[CHEST].pos), {f, 0.0f});
            float swingOffset = ai.halfSword ? 0.0f : (std::sin(runTime * 6.4f) > 0.0f ? -0.35f : 0.42f);
            ai.aiTargetAngle = wrapAngle(v2angle(aim) + swingOffset);
            ai.targetHandOffset = v2mul(aim, ai.halfSword ? 0.55f : 0.48f);
            ai.attacking = true;
        } else if (ai.aiMode == 3) {
            ai.moveInput = -dirToPl * 0.88f;
            ai.aiTargetAngle = (f > 0) ? -0.58f : (-PI_F + 0.58f);
            ai.targetHandOffset = {f * 0.30f, -0.10f};
        } else {
            ai.aiTargetAngle = (f > 0) ? -0.72f : (-PI_F + 0.72f);
            ai.targetHandOffset = {f * 0.34f, -0.15f};
            if (dist < 1.25f && def.ringOutEnabled && std::fabs(ai.nodes[PELVIS].pos.x) > def.arenaHalfW - 0.8f) {
                ai.dashBufferTimer = 0.1f;
                ai.moveInput = dirToPl;
            }
        }

        // Don't voluntarily walk off the ring-out ledge!
        if (def.ringOutEnabled) {
            float ax = ai.nodes[PELVIS].pos.x;
            if (ax > def.arenaHalfW - 0.55f && ai.moveInput > 0.0f) ai.moveInput = -0.35f;
            if (ax < -def.arenaHalfW + 0.55f && ai.moveInput < 0.0f) ai.moveInput = 0.35f;
        }

        ai.targetWeaponAngle = ai.aiTargetAngle;
    }

    void processEvents() {
        if (world.steppedPlayer) {
            audio.play(SynthAudio::FOOTSTEP, 0.28f, rng_.range(0.88f, 1.12f));
        }

        for (const auto& b : world.bindEvents) {
            spawnSparks(b.point, b.normal, static_cast<int>(10 + b.intensity * 18),
                        (b.winner == 0) ? Color{90, 232, 255, 255} : Color{255, 210, 120, 255}, 4.5f + b.intensity * 5.0f);
            rings_.push_back({b.point, 0.05f, 0.35f + b.intensity * 0.35f, 0.0f, 0.24f,
                              (b.winner == 0) ? Color{85, 226, 255, 255} : Color{255, 168, 86, 255}});
            hitStop_ = std::max(hitStop_, 0.024f + b.intensity * 0.032f);
            shakeMag_ = std::max(shakeMag_, 0.05f + b.intensity * 0.10f);

            if (b.winner == 0) {
                audio.play(SynthAudio::PARRY_RING, 0.72f, rng_.range(0.95f, 1.10f));
                callouts_.push_back({v2add(b.point, {0, -0.25f}), {0, -0.7f}, "BIND WON", {88, 232, 255, 255}, 0.0f, 0.72f});
            } else if (b.winner == 1) {
                audio.play(SynthAudio::CLASH_HEAVY, 0.72f, rng_.range(0.85f, 1.05f));
                callouts_.push_back({v2add(b.point, {0, -0.25f}), {0, -0.7f}, "OUT-LEVERED", {255, 152, 76, 255}, 0.0f, 0.72f});
            } else {
                audio.play(b.intensity > 0.55f ? SynthAudio::CLASH_HEAVY : SynthAudio::CLASH_LIGHT,
                           0.55f + b.intensity * 0.3f, rng_.range(0.9f, 1.15f));
            }
        }

        for (const auto& s : world.strikeEvents) {
            Color sparkCol = s.deflected ? Color{210, 225, 255, 255}
                           : (s.mat == ZoneMat::PADDING_GAP ? Color{255, 225, 86, 255} : Color{255, 145, 76, 255});
            spawnSparks(s.point, s.normal, s.deflected ? 12 : 20, sparkCol, s.deflected ? 4.2f : 6.2f);
            rings_.push_back({s.point, 0.04f, s.deflected ? 0.28f : 0.55f, 0.0f, 0.26f, sparkCol});

            if (s.deflected) {
                audio.play(SynthAudio::PLATE_DEFLECT, 0.65f, rng_.range(0.92f, 1.14f));
                shakeMag_ = std::max(shakeMag_, 0.045f);
                callouts_.push_back({v2add(s.point, {0, -0.2f}), {0, -0.5f}, "DEFLECT", {180, 198, 224, 255}, 0.0f, 0.6f});
            } else {
                audio.play(s.isWood ? SynthAudio::WOOD_THUD : SynthAudio::GAP_STRIKE, 0.85f, rng_.range(0.9f, 1.1f));
                hitStop_ = std::max(hitStop_, s.brokePosture ? 0.085f : 0.042f);
                shakeMag_ = std::max(shakeMag_, s.brokePosture ? 0.20f : 0.11f);
                if (s.brokePosture) {
                    audio.play(SynthAudio::POSTURE_BREAK, 0.88f, 1.0f);
                    slowMoTimer_ = 0.22f;
                }
                const char* zTag = "HIT";
                switch (s.zone) {
                    case HitZone::VISOR_HEAD:    zTag = "VISOR"; break;
                    case HitZone::GORGET_GAP:    zTag = s.isThrust ? "GORGET THRUST" : "GORGET"; break;
                    case HitZone::ARM_WRIST:     zTag = "WRIST"; break;
                    case HitZone::THIGH_LEGS:    zTag = "THIGH"; break;
                    case HitZone::CUIRASS_PLATE: zTag = "PLATE"; break;
                }
                char buf[48];
                std::snprintf(buf, sizeof(buf), "%s -%.0f", zTag, s.damage);
                callouts_.push_back({v2add(s.point, {0, -0.26f}), {0, -0.82f}, buf, sparkCol, 0.0f, 0.85f});
            }
        }
    }

    void spawnSparks(Vec2 origin, Vec2 normal, int count, Color col, float speedMax) {
        for (int i = 0; i < count; ++i) {
            float ang = v2angle(normal) + rng_.range(-1.35f, 1.35f);
            float spd = rng_.range(1.2f, speedMax);
            Spark sp{};
            sp.pos = origin;
            sp.vel = v2mul(v2fromAngle(ang), spd);
            sp.maxLife = rng_.range(0.18f, 0.48f);
            sp.size = rng_.range(1.8f, 4.0f);
            sp.color = col;
            sparks_.push_back(sp);
        }
    }

    void updateEffects(float dt) {
        for (size_t i = sparks_.size(); i > 0; --i) {
            auto& s = sparks_[i - 1];
            s.life += dt;
            s.vel.y += 12.5f * dt;
            s.pos = v2add(s.pos, v2mul(s.vel, dt));
            float fy = world.floorAtX(s.pos.x);
            if (s.pos.y > fy && fy < 1.0f) {
                s.pos.y = fy;
                s.vel.y *= -0.45f;
                s.vel.x *= 0.78f;
            }
            if (s.life >= s.maxLife) sparks_.erase(sparks_.begin() + static_cast<long>(i - 1));
        }
        for (size_t i = rings_.size(); i > 0; --i) {
            auto& r = rings_[i - 1];
            r.life += dt;
            float u = r.life / r.maxLife;
            r.radius = lerpf(0.04f, r.maxRadius, 1.0f - (1.0f - u) * (1.0f - u));
            if (r.life >= r.maxLife) rings_.erase(rings_.begin() + static_cast<long>(i - 1));
        }
        for (size_t i = callouts_.size(); i > 0; --i) {
            auto& c = callouts_[i - 1];
            c.life += dt;
            c.pos = v2add(c.pos, v2mul(c.vel, dt));
            if (c.life >= c.maxLife) callouts_.erase(callouts_.begin() + static_cast<long>(i - 1));
        }
        shakeMag_ = std::max(0.0f, shakeMag_ - dt * 0.65f);
    }

    void updateCamera(float dt) {
        const auto& p0 = world.fighters[0].nodes[PELVIS].pos;
        const auto& p1 = world.fighters[1].nodes[PELVIS].pos;
        Vec2 mid = {0.5f * (p0.x + p1.x), 0.5f * (p0.y + p1.y) - 0.14f};
        float span = std::fabs(p1.x - p0.x) + 3.1f;
        float sw = static_cast<float>(GetScreenWidth());
        float sh = static_cast<float>(GetScreenHeight());
        float targetZoom = clampf(std::min(sw / span, sh / 3.9f), 92.0f, 175.0f);

        camTarget_ = v2lerp(camTarget_, mid, clampf(dt * 7.5f, 0.0f, 1.0f));
        camZoom_ = lerpf(camZoom_, targetZoom, clampf(dt * 5.2f, 0.0f, 1.0f));

        Vec2 shake{rng_.range(-1.0f, 1.0f) * shakeMag_, rng_.range(-1.0f, 1.0f) * shakeMag_};
        camera_.target = toRL(v2add(camTarget_, shake));
        camera_.offset = {sw * 0.5f, sh * 0.58f};
        camera_.zoom = camZoom_;
        camera_.rotation = 0.0f;
    }

    void finalizeMatch() {
        mode = AppMode::RESULT;
        const auto& p = world.fighters[0];
        const auto& def = levels[selectedLevel];
        if (playerWon) {
            audio.play(SynthAudio::VICTORY_CHORD, 0.85f, 1.0f);
            float scoreTime = runTime - p.parries * 0.9f - p.gapHits * 0.7f + p.hitsTaken * 1.1f;
            if (scoreTime <= def.rankS * 0.78f && p.hitsTaken == 0) lastRank = "S+";
            else if (scoreTime <= def.rankS) lastRank = "S";
            else if (scoreTime <= def.rankA) lastRank = "A";
            else if (scoreTime <= def.rankB) lastRank = "B";
            else lastRank = "C";
            resultScore = scoreTime;
            if (pbTime <= 0.0f || runTime < pbTime) {
                newBest = true;
                pbTime = runTime;
                saveGhostPB(def.id, runTime);
            }
        } else {
            audio.play(SynthAudio::DEFEAT_DROP, 0.85f, 1.0f);
            lastRank = "—";
        }
    }

    // ---------- Rendering (Tactical Readability Style) ----------

    static void drawBackdropGradient(int sw, int sh) {
        DrawRectangleGradientV(0, 0, sw, sh, {12, 17, 26, 255}, {20, 27, 40, 255});
        // Subtle vertical architectural pillar silhouettes
        for (int i = 0; i < 9; ++i) {
            int px = static_cast<int>((i / 8.0f) * sw);
            DrawRectangle(px - 18, 0, 36, sh, {255, 255, 255, 5});
        }
        // Soft overhead tournament spotlight glow
        DrawCircleGradient(sw / 2, static_cast<int>(sh * 0.14f), sw * 0.42f, {68, 122, 175, 24}, {0, 0, 0, 0});
    }

    void drawArena() {
        const auto& lvl = world.level;
        float hw = lvl.arenaHalfW;

        // Tactical grid lines for instant distance/spacing judgement (every 1m)
        for (int m = -6; m <= 6; ++m) {
            float x = static_cast<float>(m);
            Color gc = (m == 0) ? Color{86, 114, 148, 70} : Color{70, 92, 120, 32};
            DrawLineEx({x, -3.5f}, {x, 0.0f}, 0.014f, gc);
        }

        // Main arena stone deck
        DrawRectangleV({-hw, 0.0f}, {hw * 2.0f, 0.24f}, {42, 52, 68, 255});
        DrawRectangleV({-hw, 0.24f}, {hw * 2.0f, 1.80f}, {22, 28, 39, 255});
        DrawLineEx({-hw, 0.0f}, {hw, 0.0f}, 0.032f, {158, 180, 206, 255});

        // Ring-out warning hazard stripes on outer deck edges
        if (lvl.ringOutEnabled) {
            float stripeW = 0.65f;
            for (int side : {-1, 1}) {
                float sx = (side < 0) ? -hw : (hw - stripeW);
                DrawRectangleV({sx, 0.0f}, {stripeW, 0.09f}, {228, 126, 46, 215});
                DrawLineEx({side * hw, 0.0f}, {side * hw, 0.85f}, 0.03f, {255, 130, 56, 220});
            }
        } else {
            // Solid list walls
            for (int side : {-1, 1}) {
                float wx = side * hw - (side < 0 ? 0.20f : 0.0f);
                DrawRectangleV({wx, -2.2f}, {0.20f, 2.2f}, {54, 65, 82, 255});
                DrawLineEx({side * hw, -2.2f}, {side * hw, 0.0f}, 0.03f, {132, 152, 178, 255});
            }
        }

        // Optional raised center stone step
        if (lvl.stepHalfW > 0.05f) {
            float sw = lvl.stepHalfW;
            float sh = lvl.stepHeight;
            DrawRectangleV({-sw, -sh}, {sw * 2.0f, sh + 0.02f}, {56, 68, 88, 255});
            DrawLineEx({-sw, -sh}, {sw, -sh}, 0.03f, {186, 206, 232, 255});
        }
    }

    void drawPendulum() {
        const auto& p = world.pendulum;
        if (!p.enabled) return;
        Vec2 bob = p.bobPos();
        DrawLineEx(toRL(p.pivot), toRL(bob), 0.026f, {118, 134, 154, 210});
        DrawCircleV(toRL(bob), p.radius + 0.03f, {26, 32, 42, 255});
        DrawCircleV(toRL(bob), p.radius, {86, 98, 118, 255});
        DrawRing(toRL(bob), p.radius - 0.045f, p.radius, 0, 360, 28, {255, 168, 72, 235});
    }

    void drawGhostSilhouette() {
        // Interpolate PB ghost frame closest to current runTime
        GhostFrame gf = pbGhost_.back();
        for (size_t i = 0; i < pbGhost_.size(); ++i) {
            if (pbGhost_[i].t >= runTime) {
                gf = pbGhost_[i];
                break;
            }
        }
        Color ghostCol{76, 218, 255, 72};
        DrawLineEx({gf.px, gf.py}, {gf.hx, gf.hy}, 0.05f, ghostCol);
        DrawCircleLinesV({gf.hx, gf.hy}, 0.11f, ghostCol);
        Vec2 tip = v2add({gf.hrx, gf.hry}, v2mul(v2fromAngle(gf.bladeAngle), 1.04f));
        DrawLineEx({gf.hrx, gf.hry}, toRL(tip), 0.032f, {120, 232, 255, 95});
    }

    void drawBladeTrail(const Fighter& f, Color accent) {
        if (f.trail.size() < 2) return;
        for (size_t i = 1; i < f.trail.size(); ++i) {
            const auto& a = f.trail[i - 1];
            const auto& b = f.trail[i];
            float lifeA = clampf(1.0f - b.age / 0.14f, 0.0f, 1.0f);
            float spdFactor = clampf((b.speed - 3.0f) / 11.0f, 0.0f, 1.0f);
            if (spdFactor <= 0.04f) continue;
            unsigned char alpha = static_cast<unsigned char>(lifeA * spdFactor * 155.0f);
            Color c = (b.speed > 10.5f) ? Color{255, 255, 255, alpha}
                                        : Color{accent.r, accent.g, accent.b, alpha};
            DrawTriangle(toRL(a.base), toRL(b.base), toRL(b.tip), c);
            DrawTriangle(toRL(a.base), toRL(b.tip), toRL(a.tip), c);
        }
    }

    void drawFighter(const Fighter& f, bool isPlayer) {
        // Ground contact shadow for crisp spatial anchoring
        float fx = f.nodes[PELVIS].pos.x;
        float fy = world.floorAtX(fx);
        if (fy < 0.5f) {
            DrawEllipse(static_cast<int>(fx), static_cast<int>(fy), 0, 0, BLANK);
            DrawLineEx({fx - 0.36f, fy + 0.01f}, {fx + 0.36f, fy + 0.01f}, 0.055f, {0, 0, 0, 110});
        }

        Color armorMain = isPlayer ? Color{216, 226, 240, 255} : Color{178, 126, 98, 255};
        Color armorDark = isPlayer ? Color{112, 128, 152, 255} : Color{92, 62, 50, 255};
        Color trimCol   = isPlayer ? Color{68, 218, 255, 255}  : Color{255, 146, 72, 255};
        Color padGap    = {235, 198, 72, 220};

        if (f.hitFlashTimer > 0.0f) {
            armorMain = {255, 248, 220, 255};
        }

        auto drawSeg = [&](Vec2 a, Vec2 b, float thick, Color col) {
            DrawLineEx(toRL(a), toRL(b), thick, col);
            DrawCircleV(toRL(a), thick * 0.5f, col);
            DrawCircleV(toRL(b), thick * 0.5f, col);
        };

        // Back leg & off-arm
        drawSeg(f.nodes[PELVIS].pos, f.nodes[KNEE_B].pos, 0.14f, armorDark);
        drawSeg(f.nodes[KNEE_B].pos, f.nodes[FOOT_B].pos, 0.115f, armorDark);
        drawSeg(f.nodes[CHEST].pos, f.nodes[ELBOW_L].pos, 0.105f, armorDark);
        drawSeg(f.nodes[ELBOW_L].pos, f.nodes[HAND_L].pos, 0.088f, f.halfSword ? trimCol : armorDark);

        // Front leg
        drawSeg(f.nodes[PELVIS].pos, f.nodes[KNEE_F].pos, 0.155f, armorMain);
        drawSeg(f.nodes[KNEE_F].pos, f.nodes[FOOT_F].pos, 0.125f, armorMain);

        // Vulnerable gorget/neck gap highlight ring (always readable!)
        Vec2 neckA = v2lerp(f.nodes[CHEST].pos, f.nodes[HEAD].pos, 0.30f);
        Vec2 neckB = v2lerp(f.nodes[CHEST].pos, f.nodes[HEAD].pos, 0.65f);
        drawSeg(neckA, neckB, 0.115f, padGap);

        // Torso cuirass with bright bevel rim
        drawSeg(f.nodes[PELVIS].pos, f.nodes[SPINE].pos, 0.25f, armorDark);
        drawSeg(f.nodes[SPINE].pos, f.nodes[CHEST].pos, 0.28f, armorMain);
        DrawLineEx(toRL(v2add(f.nodes[SPINE].pos, {static_cast<float>(f.facing) * 0.10f, 0})),
                   toRL(v2add(f.nodes[CHEST].pos, {static_cast<float>(f.facing) * 0.10f, 0})),
                   0.028f, trimCol);

        // Helmet & visor slit
        Vec2 head = f.nodes[HEAD].pos;
        DrawCircleV(toRL(head), 0.128f, armorMain);
        DrawRing(toRL(head), 0.108f, 0.130f, 0, 360, 24, armorDark);
        float vx = head.x + f.facing * 0.068f;
        DrawLineEx({vx - 0.045f, head.y - 0.02f}, {vx + 0.045f, head.y - 0.02f}, 0.032f, {24, 30, 42, 255});
        DrawLineEx({vx - 0.035f, head.y - 0.02f}, {vx + 0.035f, head.y - 0.02f}, 0.012f, trimCol);

        // Weapon arm & wrist marker
        drawSeg(f.nodes[CHEST].pos, f.nodes[ELBOW_R].pos, 0.118f, armorMain);
        drawSeg(f.nodes[ELBOW_R].pos, f.nodes[HAND_R].pos, 0.095f, armorMain);
        DrawCircleV(toRL(f.nodes[HAND_R].pos), 0.056f, trimCol);

        // Rigid-body weapon rendering (pommel, crossguard, forte, foible, tip)
        const auto& w = f.weapon;
        Vec2 pom = w.pommelPos();
        Vec2 tip = w.tipPos();
        Vec2 axis = w.axis();
        Vec2 perp = w.edgeNormal();
        Vec2 guardA = v2add(w.handPos, v2mul(perp, 0.13f));
        Vec2 guardB = v2sub(w.handPos, v2mul(perp, 0.13f));

        Color bladeCol = w.isWood ? Color{196, 152, 98, 255} : Color{234, 242, 255, 255};
        Color edgeHighlight = (f.swingPeakSpeed > 8.5f) ? Color{255, 255, 255, 255} : trimCol;

        // Handle & pommel counterweight
        DrawLineEx(toRL(pom), toRL(w.handPos), 0.040f, {64, 52, 46, 255});
        DrawCircleV(toRL(pom), 0.042f, armorDark);

        // Blade body (strong/forte slightly thicker than tip/foible)
        Vec2 mid = v2add(w.handPos, v2mul(axis, w.bladeLen * 0.55f));
        DrawLineEx(toRL(w.handPos), toRL(mid), w.halfWidth * 2.1f, bladeCol);
        DrawLineEx(toRL(mid), toRL(tip), w.halfWidth * 1.45f, bladeCol);
        // Sharp edge highlight line
        DrawLineEx(toRL(v2add(w.handPos, v2mul(perp, w.halfWidth * 0.7f))),
                   toRL(v2add(tip, v2mul(perp, w.halfWidth * 0.3f))), 0.014f, edgeHighlight);
        // Crossguard
        DrawLineEx(toRL(guardA), toRL(guardB), 0.036f, armorMain);

        // Diegetic bind advantage indicator ring
        if (f.bindTimer > 0.0f && f.bindAdvantage != 0.0f) {
            Color bCol = (f.bindAdvantage > 0.0f) ? Color{82, 234, 255, 220} : Color{255, 118, 72, 220};
            DrawRing(toRL(w.midPos()), 0.075f, 0.105f, 0, 360, 20, bCol);
        }

        // Diegetic half-sword posture cue
        if (f.halfSword) {
            DrawCircleV(toRL(f.nodes[HAND_L].pos), 0.052f, trimCol);
        }
        // Diegetic stagger warning diamond above head
        if (f.staggerTimer > 0.0f) {
            DrawCircleLinesV({head.x, head.y - 0.24f}, 0.06f, {255, 218, 86, 255});
        }
    }

    static void drawHitboxDebug(const Fighter& f) {
        for (const auto& c : f.capsules) {
            Color col = (c.mat == ZoneMat::PADDING_GAP) ? Color{255, 216, 62, 210} : Color{72, 226, 255, 180};
            DrawLineEx(toRL(c.a), toRL(c.b), c.radius * 2.0f, Fade(col, 0.22f));
            DrawCircleLinesV(toRL(c.a), c.radius, col);
            DrawCircleLinesV(toRL(c.b), c.radius, col);
        }
        // Draw exact weapon swept capsule from prev -> curr
        const auto& w = f.weapon;
        DrawLineEx(toRL(w.prevTipPos()), toRL(w.tipPos()), 0.020f, {255, 92, 228, 220});
        DrawLineEx(toRL(w.handPos), toRL(w.tipPos()), w.halfWidth * 2.0f, {255, 92, 228, 130});
        DrawCircleLinesV(toRL(w.tipPos()), w.halfWidth * 1.4f, {255, 92, 228, 255});
    }

    void drawDebugContacts() {
        for (const auto& c : world.debugContacts) {
            Color col = c.isBind ? Color{90, 240, 255, 255} : Color{255, 120, 72, 255};
            DrawCircleV(toRL(c.point), 0.045f, col);
            DrawLineEx(toRL(c.point), toRL(v2add(c.point, v2mul(c.normal, 0.28f))), 0.020f, col);
        }
    }

    void drawEffects() {
        for (const auto& r : rings_) {
            float a = clampf(1.0f - r.life / r.maxLife, 0.0f, 1.0f);
            DrawRing(toRL(r.pos), r.radius - 0.025f, r.radius, 0, 360, 28, Fade(r.color, a));
        }
        for (const auto& s : sparks_) {
            float a = clampf(1.0f - s.life / s.maxLife, 0.0f, 1.0f);
            Vec2 tail = v2sub(s.pos, v2mul(s.vel, 0.032f));
            DrawLineEx(toRL(tail), toRL(s.pos), 0.018f * (s.size / 2.5f), Fade(s.color, a));
        }
        for (const auto& c : callouts_) {
            float a = clampf(1.0f - c.life / c.maxLife, 0.0f, 1.0f);
            Vector2 sp = GetWorldToScreen2D(toRL(c.pos), camera_);
            (void)sp; // screen-space callouts drawn in drawHud for crisp font scaling
            (void)a;
        }
    }

    void drawHud(int sw, int sh) {
        // Screen-space crisp floating combat callouts
        for (const auto& c : callouts_) {
            float a = clampf(1.0f - c.life / c.maxLife, 0.0f, 1.0f);
            Vector2 sp = GetWorldToScreen2D(toRL(c.pos), camera_);
            int tw = MeasureText(c.text.c_str(), 18);
            DrawText(c.text.c_str(), static_cast<int>(sp.x) - tw / 2, static_cast<int>(sp.y), 18, Fade(c.color, a));
        }

        const auto& p0 = world.fighters[0];
        const auto& p1 = world.fighters[1];
        const auto& def = levels[selectedLevel];

        auto drawBar = [&](int x, int y, int w, int h, float ratio, Color fill, bool flip) {
            DrawRectangle(x, y, w, h, {12, 16, 24, 215});
            int fw = static_cast<int>(w * clampf(ratio, 0.0f, 1.0f));
            DrawRectangle(flip ? (x + w - fw) : x, y, fw, h, fill);
            DrawRectangleLines(x, y, w, h, {120, 140, 168, 175});
        };

        int bw = std::min(340, sw / 3 - 20);
        // Player panel (left)
        DrawText("CHALLENGER", 28, 20, 16, {180, 224, 255, 255});
        drawBar(28, 42, bw, 18, p0.integrity / p0.maxIntegrity, {72, 214, 255, 255}, false);
        drawBar(28, 65, bw, 8,  p0.poise / p0.maxPoise, {245, 208, 92, 255}, false);
        drawBar(28, 77, static_cast<int>(bw * 0.72f), 6, p0.stamina / p0.maxStamina, {118, 232, 168, 255}, false);

        // Enemy panel (right)
        int rx = sw - 28 - bw;
        int nameW = MeasureText(def.opponent.c_str(), 16);
        DrawText(def.opponent.c_str(), sw - 28 - nameW, 20, 16, {255, 186, 128, 255});
        drawBar(rx, 42, bw, 18, p1.integrity / p1.maxIntegrity, {255, 136, 72, 255}, true);
        drawBar(rx, 65, bw, 8,  p1.poise / p1.maxPoise, {245, 208, 92, 255}, true);
        drawBar(rx + static_cast<int>(bw * 0.28f), 77, static_cast<int>(bw * 0.72f), 6, p1.stamina / p1.maxStamina, {118, 232, 168, 255}, true);

        // Center speedrun timer & stage badge
        char tbuf[64];
        std::snprintf(tbuf, sizeof(tbuf), "%05.2fs", runTime);
        int tw = MeasureText(tbuf, 28);
        DrawText(tbuf, sw / 2 - tw / 2, 18, 28, {236, 244, 255, 255});
        int stW = MeasureText(def.title.c_str(), 14);
        DrawText(def.title.c_str(), sw / 2 - stW / 2, 50, 14, {148, 172, 200, 220});

        if (pbTime > 0.0f) {
            char pbBuf[48];
            std::snprintf(pbBuf, sizeof(pbBuf), "PB %05.2fs", pbTime);
            int pbW = MeasureText(pbBuf, 13);
            DrawText(pbBuf, sw / 2 - pbW / 2, 68, 13, {86, 222, 255, 195});
        }

        // Bottom live telemetry strip
        char tele[160];
        std::snprintf(tele, sizeof(tele),
            "TIP %.1f m/s   STANCE: %s   PARRIES: %d   GAP HITS: %d   |   [LMB] Cut  [RMB/Q] Half-Sword  [Shift] Brace  [Space] Lunge  [H] Hitboxes  [G] Ghost  [R] Reset",
            p0.swingPeakSpeed, p0.halfSword ? "HALF-SWORD" : (p0.bracing ? "GUARD" : "OPEN"),
            p0.parries, p0.gapHits);
        DrawRectangle(0, sh - 32, sw, 32, {10, 14, 22, 210});
        DrawText(tele, 18, sh - 23, 13, {178, 198, 224, 235});
    }

    void drawMenuOverlay(int sw, int sh) {
        DrawRectangle(0, 0, sw, sh, {9, 13, 21, 175});
        const char* title = "IRONARC";
        int tw = MeasureText(title, 66);
        DrawText(title, sw / 2 - tw / 2, sh / 2 - 175, 66, {236, 244, 255, 255});
        const char* tag = "240 Hz Active-Ragdoll Physics Dueler  ·  Swept Capsule Hitboxes";
        int tagW = MeasureText(tag, 18);
        DrawText(tag, sw / 2 - tagW / 2, sh / 2 - 102, 18, {86, 222, 255, 235});

        const auto& def = levels[selectedLevel];
        int cardW = 540, cardH = 148;
        int cx = sw / 2 - cardW / 2, cy = sh / 2 - 48;
        DrawRectangle(cx, cy, cardW, cardH, {18, 25, 38, 240});
        DrawRectangleLines(cx, cy, cardW, cardH, {86, 212, 255, 190});

        DrawText(def.title.c_str(), cx + 26, cy + 20, 26, {245, 248, 255, 255});
        DrawText(def.subtitle.c_str(), cx + 26, cy + 56, 15, {176, 196, 220, 255});

        char meta[128];
        std::snprintf(meta, sizeof(meta), "Foe: %s   |   Rank S <= %.1fs   |   %s",
                      def.opponent.c_str(), def.rankS, def.ringOutEnabled ? "Ring-Out ON" : "Walled List");
        DrawText(meta, cx + 26, cy + 88, 15, {255, 186, 112, 245});

        char nav[96];
        std::snprintf(nav, sizeof(nav), "< A / D > or [1-%zu] Select Trial   ·   [ENTER / SPACE] Fight", levels.size());
        int navW = MeasureText(nav, 16);
        DrawText(nav, sw / 2 - navW / 2, cy + cardH + 26, 16, {218, 232, 248, 245});
    }

    void drawPauseOverlay(int sw, int sh) {
        DrawRectangle(0, 0, sw, sh, {8, 12, 20, 185});
        const char* p = "PAUSED";
        DrawText(p, sw / 2 - MeasureText(p, 48) / 2, sh / 2 - 60, 48, {236, 244, 255, 255});
        const char* h = "[ESC/P] Resume   ·   [R] Restart   ·   [BACKSPACE] Menu";
        DrawText(h, sw / 2 - MeasureText(h, 18) / 2, sh / 2 + 10, 18, {172, 196, 222, 255});
    }

    void drawResultOverlay(int sw, int sh) {
        DrawRectangle(0, 0, sw, sh, {8, 12, 20, 180});
        const char* heading = playerWon ? "BOUT WON" : "DEFEATED";
        Color hCol = playerWon ? Color{82, 234, 255, 255} : Color{255, 126, 76, 255};
        DrawText(heading, sw / 2 - MeasureText(heading, 54) / 2, sh / 2 - 140, 54, hCol);

        const auto& p = world.fighters[0];
        char stats[160];
        std::snprintf(stats, sizeof(stats),
            "Time: %.2fs %s   |   Rank: %s   |   Parries: %d   |   Gap Hits: %d   |   Deflects: %d",
            runTime, newBest ? "(NEW PB!)" : "", lastRank.c_str(), p.parries, p.gapHits, p.deflectsTaken);
        DrawText(stats, sw / 2 - MeasureText(stats, 18) / 2, sh / 2 - 64, 18, {232, 240, 252, 255});

        const char* sub = playerWon
            ? "[ENTER / SPACE] Next Trial   ·   [R] Retry   ·   [ESC] Menu"
            : "[ENTER / R] Rematch   ·   [ESC] Menu";
        DrawText(sub, sw / 2 - MeasureText(sub, 18) / 2, sh / 2 + 4, 18, {168, 196, 224, 255});
    }
};

} // namespace ia
