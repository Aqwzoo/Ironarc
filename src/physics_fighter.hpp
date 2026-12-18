#pragma once

#include "math_json.hpp"
#include <array>
#include <string>
#include <vector>

namespace ia {

struct LevelDef {
    int id = 1;
    std::string title = "I · The Wooden List";
    std::string subtitle = "Learn edge alignment, spacing, and clean binds.";
    std::string opponent = "Feder Squire";
    float arenaHalfW = 5.4f;
    float stepHalfW = 0.0f;
    float stepHeight = 0.0f;
    bool pendulum = false;
    bool ringOutEnabled = false;
    float enemyIntegrity = 80.0f;
    float enemyPoise = 75.0f;
    float enemyBladeLen = 0.98f;
    float enemyPommelLen = 0.24f;
    float enemyWeaponMass = 1.4f;
    bool enemyWood = true;
    float enemyArmorFactor = 0.5f;
    float aiReaction = 0.40f;
    float aiAggression = 0.45f;
    float aiFeintRate = 0.14f;
    float aiHalfSwordRate = 0.12f;
    float aiParrySkill = 0.42f;
    float parTime = 18.0f;
    float rankS = 10.5f;
    float rankA = 16.0f;
    float rankB = 25.0f;
};

enum NodeId {
    PELVIS = 0,
    SPINE,
    CHEST,
    HEAD,
    ELBOW_R,
    HAND_R,
    ELBOW_L,
    HAND_L,
    KNEE_F,
    FOOT_F,
    KNEE_B,
    FOOT_B,
    NODE_COUNT
};

enum class HitZone {
    VISOR_HEAD,
    GORGET_GAP,
    CUIRASS_PLATE,
    ARM_WRIST,
    THIGH_LEGS
};

enum class ZoneMat {
    STEEL_PLATE,
    PADDING_GAP
};

struct VerletNode {
    Vec2 pos{};
    Vec2 prev{};
    float invMass = 1.0f;
};

struct DistConstraint {
    int a = 0;
    int b = 0;
    float rest = 0.0f;
    float stiffness = 0.95f;
};

struct HitCapsule {
    Vec2 a{}, b{};
    Vec2 prevA{}, prevB{};
    float radius = 0.08f;
    HitZone zone = HitZone::CUIRASS_PLATE;
    ZoneMat mat = ZoneMat::STEEL_PLATE;
    int owner = 0;
};

struct WeaponBody {
    float pommelLen = 0.25f;
    float bladeLen = 1.04f;
    float halfWidth = 0.032f;
    float mass = 1.55f;
    float inertia = 0.24f;
    bool isWood = false;

    float angle = -0.55f;
    float prevAngle = -0.55f;
    float angVel = 0.0f;
    Vec2 handPos{};
    Vec2 prevHandPos{};

    void recomputeInertia() {
        float full = pommelLen + bladeLen;
        float comOffset = (bladeLen * 0.5f) - (pommelLen * 0.5f);
        inertia = std::max(0.08f, (1.0f / 12.0f) * mass * full * full + mass * comOffset * comOffset * 0.65f);
    }

    Vec2 axis() const { return v2fromAngle(angle); }
    Vec2 edgeNormal() const { return v2perp(axis()); }
    Vec2 pommelPos() const { return v2sub(handPos, v2mul(axis(), pommelLen)); }
    Vec2 midPos() const { return v2add(handPos, v2mul(axis(), bladeLen * 0.44f)); }
    Vec2 tipPos() const { return v2add(handPos, v2mul(axis(), bladeLen)); }

    Vec2 prevAxis() const { return v2fromAngle(prevAngle); }
    Vec2 prevPommelPos() const { return v2sub(prevHandPos, v2mul(prevAxis(), pommelLen)); }
    Vec2 prevTipPos() const { return v2add(prevHandPos, v2mul(prevAxis(), bladeLen)); }

    Vec2 pointVelocity(float distFromHand, Vec2 handVel) const {
        Vec2 tangent = v2perp(axis());
        return v2add(handVel, v2mul(tangent, angVel * distFromHand));
    }
};

struct TrailSample {
    Vec2 base{};
    Vec2 tip{};
    float speed = 0.0f;
    float age = 0.0f;
};

struct BindEvent {
    Vec2 point{};
    Vec2 normal{};
    float intensity = 0.0f;
    int winner = -1; // 0 = player, 1 = enemy, -1 = even
};

struct StrikeEvent {
    Vec2 point{};
    Vec2 normal{};
    int attacker = 0;
    int defender = 1;
    HitZone zone = HitZone::CUIRASS_PLATE;
    ZoneMat mat = ZoneMat::STEEL_PLATE;
    float damage = 0.0f;
    float poiseDamage = 0.0f;
    float tipSpeed = 0.0f;
    float edgeAlign = 0.0f;
    bool deflected = false;
    bool isThrust = false;
    bool isWood = false;
    bool brokePosture = false;
};

struct DebugContact {
    Vec2 point{};
    Vec2 normal{};
    bool isBind = false;
    float ttl = 0.0f;
};

struct PendulumHazard {
    bool enabled = false;
    Vec2 pivot{0.0f, -4.65f};
    float length = 3.15f;
    float radius = 0.28f;
    float angle = 0.72f;
    float angVel = 0.0f;

    Vec2 bobPos() const {
        return {pivot.x + std::sin(angle) * length, pivot.y + std::cos(angle) * length};
    }

    Vec2 bobVel() const {
        return {std::cos(angle) * length * angVel, -std::sin(angle) * length * angVel};
    }
};

struct Fighter {
    int id = 0;
    bool isPlayer = false;
    std::string name;
    int facing = 1;

    std::array<VerletNode, NODE_COUNT> nodes{};
    std::vector<DistConstraint> constraints;
    WeaponBody weapon{};
    std::array<HitCapsule, 5> capsules{};
    std::vector<TrailSample> trail;

    float integrity = 100.0f;
    float maxIntegrity = 100.0f;
    float poise = 100.0f;
    float maxPoise = 100.0f;
    float stamina = 100.0f;
    float maxStamina = 100.0f;
    float armorFactor = 0.85f;

    float moveInput = 0.0f;
    bool crouching = false;
    bool bracing = false;
    bool halfSword = false;
    bool attacking = false;

    float targetWeaponAngle = -0.55f;
    Vec2 targetHandOffset{0.34f, -0.10f};

    float stridePhase = 0.0f;
    float stepSoundCooldown = 0.0f;
    bool grounded = true;
    float coyoteTimer = 0.0f;
    float dashBufferTimer = 0.0f;
    float dashCooldown = 0.0f;

    float staggerTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float lastZoneTimer = 0.0f;
    HitZone lastZone = HitZone::CUIRASS_PLATE;
    float weaponClashCooldown = 0.0f;
    float bodyHitCooldown = 0.0f;
    float bindTimer = 0.0f;
    float bindAdvantage = 0.0f;
    float swingPeakSpeed = 0.0f;
    float whooshCooldown = 0.0f;

    bool ringOut = false;
    bool defeated = false;
    int parries = 0;
    int cleanHits = 0;
    int deflectsTaken = 0;
    int hitsTaken = 0;
    int gapHits = 0;

    // AI brain state
    float aiTimer = 0.0f;
    float aiFeintTimer = 0.0f;
    float aiTargetAngle = -0.55f;
    int aiMode = 0; // 0=neutral, 1=press, 2=feint, 3=retreat, 4=punish, 5=parry

    void spawn(int fighterId, bool player, const std::string& label, float startX, int faceDir,
               float hp, float ps, float bladeLen, float pommelLen, float wMass, bool wood, float armor) {
        id = fighterId;
        isPlayer = player;
        name = label;
        facing = faceDir;
        maxIntegrity = integrity = hp;
        maxPoise = poise = ps;
        maxStamina = stamina = 100.0f;
        armorFactor = armor;

        weapon = WeaponBody{};
        weapon.pommelLen = pommelLen;
        weapon.bladeLen = bladeLen;
        weapon.mass = wMass;
        weapon.isWood = wood;
        weapon.recomputeInertia();

        float f = static_cast<float>(faceDir);
        auto place = [&](int idx, float dx, float y, float mass) {
            nodes[idx].pos = {startX + dx * f, y};
            nodes[idx].prev = nodes[idx].pos;
            nodes[idx].invMass = 1.0f / mass;
        };

        place(PELVIS,  0.00f, -0.90f, 14.0f);
        place(SPINE,   0.01f, -1.14f, 11.0f);
        place(CHEST,   0.02f, -1.39f, 13.0f);
        place(HEAD,    0.03f, -1.67f,  5.5f);
        place(ELBOW_R, 0.20f, -1.24f,  2.5f);
        place(HAND_R,  0.37f, -1.30f,  1.6f);
        place(ELBOW_L, -0.14f, -1.20f, 2.3f);
        place(HAND_L,  0.14f, -1.28f,  1.4f);
        place(KNEE_F,  0.18f, -0.47f,  4.4f);
        place(FOOT_F,  0.22f, -0.02f,  2.6f);
        place(KNEE_B, -0.18f, -0.47f,  4.4f);
        place(FOOT_B, -0.22f, -0.02f,  2.6f);

        weapon.angle = weapon.prevAngle = (faceDir > 0) ? -0.62f : (-PI_F + 0.62f);
        targetWeaponAngle = weapon.angle;
        weapon.handPos = weapon.prevHandPos = nodes[HAND_R].pos;
        weapon.angVel = 0.0f;

        constraints.clear();
        auto link = [&](int a, int b, float stiff) {
            constraints.push_back({a, b, v2dist(nodes[a].pos, nodes[b].pos), stiff});
        };
        link(PELVIS, SPINE, 0.99f);
        link(SPINE, CHEST, 0.99f);
        link(CHEST, HEAD, 0.97f);
        link(CHEST, ELBOW_R, 0.95f);
        link(ELBOW_R, HAND_R, 0.95f);
        link(CHEST, ELBOW_L, 0.92f);
        link(ELBOW_L, HAND_L, 0.92f);
        link(PELVIS, KNEE_F, 0.96f);
        link(KNEE_F, FOOT_F, 0.96f);
        link(PELVIS, KNEE_B, 0.96f);
        link(KNEE_B, FOOT_B, 0.96f);

        trail.clear();
        moveInput = 0.0f;
        crouching = bracing = halfSword = attacking = false;
        stridePhase = 0.0f;
        stepSoundCooldown = 0.0f;
        grounded = true;
        coyoteTimer = 0.13f;
        dashBufferTimer = dashCooldown = 0.0f;
        staggerTimer = hitFlashTimer = lastZoneTimer = 0.0f;
        weaponClashCooldown = bodyHitCooldown = bindTimer = bindAdvantage = 0.0f;
        swingPeakSpeed = whooshCooldown = 0.0f;
        ringOut = defeated = false;
        parries = cleanHits = deflectsTaken = hitsTaken = gapHits = 0;
        aiTimer = 0.12f;
        aiFeintTimer = 0.0f;
        aiTargetAngle = weapon.angle;
        aiMode = 0;
        syncCapsules(true);
    }

    void savePrevCapsules() {
        for (auto& c : capsules) {
            c.prevA = c.a;
            c.prevB = c.b;
        }
    }

    void syncCapsules(bool snapPrev = false) {
        Vec2 pelvis = nodes[PELVIS].pos;
        Vec2 spine = nodes[SPINE].pos;
        Vec2 chest = nodes[CHEST].pos;
        Vec2 head = nodes[HEAD].pos;
        Vec2 kneeAvg = v2mul(v2add(nodes[KNEE_F].pos, nodes[KNEE_B].pos), 0.5f);
        Vec2 footAvg = v2mul(v2add(nodes[FOOT_F].pos, nodes[FOOT_B].pos), 0.5f);

        Vec2 neckBase = v2lerp(chest, head, 0.32f);
        Vec2 neckTop = v2lerp(chest, head, 0.62f);

        // 0: Head / Visor
        capsules[0].a = v2lerp(chest, head, 0.78f);
        capsules[0].b = v2add(head, {0.0f, -0.04f});
        capsules[0].radius = 0.115f;
        capsules[0].zone = HitZone::VISOR_HEAD;
        capsules[0].mat = ZoneMat::PADDING_GAP;
        capsules[0].owner = id;

        // 1: Narrow Gorget / Neck gap (high-skill half-sword target!)
        capsules[1].a = neckBase;
        capsules[1].b = neckTop;
        capsules[1].radius = 0.068f;
        capsules[1].zone = HitZone::GORGET_GAP;
        capsules[1].mat = ZoneMat::PADDING_GAP;
        capsules[1].owner = id;

        // 2: Curved Cuirass steel plate (deflects sloppy cuts)
        capsules[2].a = v2lerp(pelvis, spine, 0.35f);
        capsules[2].b = chest;
        capsules[2].radius = 0.145f;
        capsules[2].zone = HitZone::CUIRASS_PLATE;
        capsules[2].mat = ZoneMat::STEEL_PLATE;
        capsules[2].owner = id;

        // 3: Dominant Weapon Arm & Wrist (vulnerable when overextended)
        capsules[3].a = nodes[ELBOW_R].pos;
        capsules[3].b = nodes[HAND_R].pos;
        capsules[3].radius = 0.056f;
        capsules[3].zone = HitZone::ARM_WRIST;
        capsules[3].mat = ZoneMat::PADDING_GAP;
        capsules[3].owner = id;

        // 4: Thighs & Legs (disrupts footing and poise)
        capsules[4].a = v2lerp(pelvis, kneeAvg, 0.25f);
        capsules[4].b = v2lerp(kneeAvg, footAvg, 0.45f);
        capsules[4].radius = 0.105f;
        capsules[4].zone = HitZone::THIGH_LEGS;
        capsules[4].mat = ZoneMat::STEEL_PLATE;
        capsules[4].owner = id;

        if (snapPrev) savePrevCapsules();
    }
};

class PhysicsWorld {
public:
    static constexpr float FIXED_DT = 1.0f / 240.0f;
    static constexpr float GRAVITY = 14.5f;

    LevelDef level{};
    std::array<Fighter, 2> fighters{};
    PendulumHazard pendulum{};
    std::vector<BindEvent> bindEvents;
    std::vector<StrikeEvent> strikeEvents;
    std::vector<DebugContact> debugContacts;
    bool steppedPlayer = false;

    float floorAtX(float x) const {
        if (level.ringOutEnabled && std::fabs(x) > level.arenaHalfW) {
            return 2.6f; // drop ledge past ring-out boundary
        }
        if (level.stepHalfW > 0.05f && std::fabs(x) < level.stepHalfW) {
            return -level.stepHeight;
        }
        return 0.0f;
    }

    void loadLevel(const LevelDef& def) {
        level = def;
        fighters[0].spawn(0, true, "Challenger", -1.55f, 1,
                          100.0f, 100.0f, 1.04f, 0.25f, 1.55f, false, 0.85f);
        fighters[1].spawn(1, false, def.opponent, 1.55f, -1,
                          def.enemyIntegrity, def.enemyPoise,
                          def.enemyBladeLen, def.enemyPommelLen, def.enemyWeaponMass,
                          def.enemyWood, def.enemyArmorFactor);

        pendulum = PendulumHazard{};
        pendulum.enabled = def.pendulum;
        pendulum.angle = 0.82f;
        pendulum.angVel = 0.0f;
        bindEvents.clear();
        strikeEvents.clear();
        debugContacts.clear();
    }

    void clearFrameEvents() {
        bindEvents.clear();
        strikeEvents.clear();
        steppedPlayer = false;
    }

    void step(float dt) {
        // Auto-orient facing direction unless actively staggered far past center
        if (!fighters[0].defeated && !fighters[1].defeated) {
            float dx = fighters[1].nodes[PELVIS].pos.x - fighters[0].nodes[PELVIS].pos.x;
            if (std::fabs(dx) > 0.14f) {
                fighters[0].facing = (dx >= 0.0f) ? 1 : -1;
                fighters[1].facing = -fighters[0].facing;
            }
        }

        // Decay debug contact markers
        for (size_t i = debugContacts.size(); i > 0; --i) {
            debugContacts[i - 1].ttl -= dt;
            if (debugContacts[i - 1].ttl <= 0.0f) debugContacts.erase(debugContacts.begin() + static_cast<long>(i - 1));
        }

        // Step swinging counterweight hazard
        if (pendulum.enabled) {
            constexpr float gPend = 11.2f;
            float alpha = -(gPend / pendulum.length) * std::sin(pendulum.angle);
            pendulum.angVel += alpha * dt;
            // Gentle sustain drive so pendulum keeps rhythm indefinitely
            if (std::fabs(pendulum.angle) < 0.08f && std::fabs(pendulum.angVel) < 2.2f) {
                pendulum.angVel += (pendulum.angVel >= 0.0f ? 1.0f : -1.0f) * 1.4f * dt;
            }
            pendulum.angle += pendulum.angVel * dt;
            pendulum.angle = clampf(pendulum.angle, -0.98f, 0.98f);
        }

        // Step both fighters (Verlet integration + active muscle PD + weapon inertia)
        for (auto& f : fighters) {
            f.savePrevCapsules();
            f.weapon.prevAngle = f.weapon.angle;
            f.weapon.prevHandPos = f.weapon.handPos;
            stepFighterBody(f, dt);
        }

        // Iterative distance & ground constraints (10 Gauss-Seidel passes for solid bones)
        for (int iter = 0; iter < 10; ++iter) {
            for (auto& f : fighters) {
                solveConstraints(f);
            }
            solveBodySeparation();
        }

        // Sync rigid weapons, update hitboxes, and resolve swept CCD collisions
        for (auto& f : fighters) {
            stepFighterWeapon(f, dt);
            f.syncCapsules(false);
        }

        resolvePendulumHits();
        resolveWeaponBindCCD();
        resolveBladeVsBodyCCD(0, 1);
        resolveBladeVsBodyCCD(1, 0);

        // Update trailing ribbons & check defeat/ring-out
        for (auto& f : fighters) {
            updateTrail(f, dt);
            if (level.ringOutEnabled && f.nodes[PELVIS].pos.y > 0.72f) {
                f.ringOut = true;
                f.defeated = true;
                f.integrity = 0.0f;
            }
            if (f.integrity <= 0.0f) {
                f.integrity = 0.0f;
                f.defeated = true;
            }
        }
    }

private:
    static void addForce(VerletNode& n, Vec2 force, float dt) {
        if (n.invMass <= 0.0f) return;
        Vec2 disp = v2mul(force, n.invMass * dt * dt);
        n.pos = v2add(n.pos, disp);
    }

    static void applySpring(VerletNode& n, Vec2 target, float kp, float kd, float dt) {
        Vec2 vel = v2mul(v2sub(n.pos, n.prev), 1.0f / std::max(EPS, dt));
        Vec2 err = v2sub(target, n.pos);
        Vec2 f = v2sub(v2mul(err, kp), v2mul(vel, kd));
        f = v2clampLen(f, 950.0f);
        addForce(n, f, dt);
    }

    void stepFighterBody(Fighter& f, float dt) {
        f.staggerTimer = std::max(0.0f, f.staggerTimer - dt);
        f.hitFlashTimer = std::max(0.0f, f.hitFlashTimer - dt);
        f.lastZoneTimer = std::max(0.0f, f.lastZoneTimer - dt);
        f.weaponClashCooldown = std::max(0.0f, f.weaponClashCooldown - dt);
        f.bodyHitCooldown = std::max(0.0f, f.bodyHitCooldown - dt);
        f.bindTimer = std::max(0.0f, f.bindTimer - dt);
        f.dashCooldown = std::max(0.0f, f.dashCooldown - dt);
        f.dashBufferTimer = std::max(0.0f, f.dashBufferTimer - dt);
        f.whooshCooldown = std::max(0.0f, f.whooshCooldown - dt);
        f.stepSoundCooldown = std::max(0.0f, f.stepSoundCooldown - dt);

        if (f.bindTimer <= 0.0f) f.bindAdvantage = 0.0f;

        if (!f.defeated) {
            float stamDrain = (f.bracing ? 9.0f : 0.0f) + (f.halfSword ? 2.8f : 0.0f);
            float stamRegen = (f.attacking || f.staggerTimer > 0.0f) ? 8.5f : 23.0f;
            f.stamina = clampf(f.stamina + (stamRegen - stamDrain) * dt, 0.0f, f.maxStamina);
            if (f.staggerTimer <= 0.0f) {
                f.poise = clampf(f.poise + 13.5f * dt, 0.0f, f.maxPoise);
            }
        }

        // Verlet integration
        float drag = f.defeated ? 0.992f : 0.986f;
        for (auto& n : f.nodes) {
            Vec2 vel = v2mul(v2sub(n.pos, n.prev), drag);
            vel = v2clampLen(vel, 11.5f * dt);
            n.prev = n.pos;
            n.pos = v2add(n.pos, vel);
            n.pos.y += GRAVITY * dt * dt;
        }

        if (f.defeated) return; // pure relaxed ragdoll on KO!

        // Check foot grounding + coyote time
        float flF = floorAtX(f.nodes[FOOT_F].pos.x);
        float flB = floorAtX(f.nodes[FOOT_B].pos.x);
        bool touchF = f.nodes[FOOT_F].pos.y >= flF - 0.08f;
        bool touchB = f.nodes[FOOT_B].pos.y >= flB - 0.08f;
        f.grounded = touchF || touchB;
        if (f.grounded) {
            f.coyoteTimer = 0.13f;
        } else {
            f.coyoteTimer = std::max(0.0f, f.coyoteTimer - dt);
        }

        // Buffered step-dash / lunge using coyote time window
        if (f.dashBufferTimer > 0.0f && f.coyoteTimer > 0.0f && f.dashCooldown <= 0.0f &&
            f.staggerTimer <= 0.0f && f.stamina >= 18.0f) {
            float dir = (std::fabs(f.moveInput) > 0.05f) ? (f.moveInput > 0.0f ? 1.0f : -1.0f)
                                                         : static_cast<float>(f.facing);
            float impulseX = dir * 4.4f * dt;
            float impulseY = -2.35f * dt;
            for (int i : {PELVIS, SPINE, CHEST, HEAD}) {
                f.nodes[i].prev.x -= impulseX;
                f.nodes[i].prev.y -= impulseY;
            }
            f.stamina -= 18.0f;
            f.dashBufferTimer = 0.0f;
            f.dashCooldown = 0.56f;
            f.coyoteTimer = 0.0f;
        }

        // Active-ragdoll muscle strength scales smoothly with poise & stagger
        float poiseRatio = 0.35f + 0.65f * (f.poise / f.maxPoise);
        float staggerMult = (f.staggerTimer > 0.0f) ? 0.22f : 1.0f;
        float stiffScale = poiseRatio * staggerMult * (f.bracing ? 1.25f : 1.0f);

        float footMidX = 0.5f * (f.nodes[FOOT_F].pos.x + f.nodes[FOOT_B].pos.x);
        float baseFloor = floorAtX(f.nodes[PELVIS].pos.x);
        float crouchOffset = f.crouching ? 0.21f : 0.0f;
        float standH = 0.90f - crouchOffset;

        // Horizontal footwork velocity drive
        float moveSpeed = f.bracing ? 1.9f : (f.halfSword ? 2.55f : 3.25f);
        float desiredVx = f.moveInput * moveSpeed;
        if (f.grounded && f.staggerTimer <= 0.0f) {
            float pelVx = (f.nodes[PELVIS].pos.x - f.nodes[PELVIS].prev.x) / dt;
            float driveF = clampf((desiredVx - pelVx) * 170.0f * stiffScale, -360.0f, 360.0f);
            addForce(f.nodes[PELVIS], {driveF, 0.0f}, dt);
            addForce(f.nodes[CHEST], {driveF * 0.48f, 0.0f}, dt);
        }

        // Balance spring keeping pelvis/spine/chest/head upright
        float lean = f.moveInput * 0.08f + static_cast<float>(f.facing) * (f.attacking ? 0.11f : 0.03f);
        float pelTargetX = lerpf(footMidX, f.nodes[PELVIS].pos.x, 0.55f);
        applySpring(f.nodes[PELVIS], {pelTargetX, baseFloor - standH}, 620.0f * stiffScale, 52.0f * stiffScale, dt);
        applySpring(f.nodes[SPINE],  {f.nodes[PELVIS].pos.x + lean * 0.5f, baseFloor - standH - 0.24f}, 560.0f * stiffScale, 46.0f * stiffScale, dt);
        applySpring(f.nodes[CHEST],  {f.nodes[PELVIS].pos.x + lean, baseFloor - standH - 0.49f}, 600.0f * stiffScale, 50.0f * stiffScale, dt);
        applySpring(f.nodes[HEAD],   {f.nodes[CHEST].pos.x + lean * 0.25f, f.nodes[CHEST].pos.y - 0.28f}, 310.0f * stiffScale, 28.0f * stiffScale, dt);

        // Procedural stride gait for front & back feet
        if (std::fabs(f.moveInput) > 0.08f && f.grounded && f.staggerTimer <= 0.0f) {
            float prevSin = std::sin(f.stridePhase);
            f.stridePhase += dt * (7.2f + std::fabs(f.moveInput) * 3.8f);
            float curSin = std::sin(f.stridePhase);
            if (f.isPlayer && prevSin <= 0.0f && curSin > 0.0f && f.stepSoundCooldown <= 0.0f) {
                steppedPlayer = true;
                f.stepSoundCooldown = 0.22f;
            }
        }
        float stanceW = f.bracing ? 0.28f : 0.22f;
        float strideA = std::sin(f.stridePhase);
        float strideB = std::sin(f.stridePhase + PI_F);
        float ampX = (std::fabs(f.moveInput) > 0.08f) ? 0.24f : 0.0f;
        float liftF = (std::fabs(f.moveInput) > 0.08f) ? std::max(0.0f, std::cos(f.stridePhase)) * 0.14f : 0.0f;
        float liftB = (std::fabs(f.moveInput) > 0.08f) ? std::max(0.0f, std::cos(f.stridePhase + PI_F)) * 0.14f : 0.0f;

        Vec2 footFTgt{f.nodes[PELVIS].pos.x + static_cast<float>(f.facing) * stanceW + strideA * ampX, 0.0f};
        Vec2 footBTgt{f.nodes[PELVIS].pos.x - static_cast<float>(f.facing) * stanceW + strideB * ampX, 0.0f};
        footFTgt.y = floorAtX(footFTgt.x) - 0.02f - liftF;
        footBTgt.y = floorAtX(footBTgt.x) - 0.02f - liftB;

        applySpring(f.nodes[FOOT_F], footFTgt, 460.0f * stiffScale, 42.0f * stiffScale, dt);
        applySpring(f.nodes[FOOT_B], footBTgt, 460.0f * stiffScale, 42.0f * stiffScale, dt);

        // Keep knees slightly bent forward for athletic posture
        applySpring(f.nodes[KNEE_F], {0.5f * (f.nodes[PELVIS].pos.x + f.nodes[FOOT_F].pos.x) + f.facing * 0.08f, baseFloor - standH * 0.52f}, 120.0f * stiffScale, 14.0f, dt);
        applySpring(f.nodes[KNEE_B], {0.5f * (f.nodes[PELVIS].pos.x + f.nodes[FOOT_B].pos.x) + f.facing * 0.04f, baseFloor - standH * 0.52f}, 120.0f * stiffScale, 14.0f, dt);

        // Weapon hand (HAND_R) spring tracks aim offset around shoulder
        Vec2 handTgt = v2add(f.nodes[CHEST].pos, f.targetHandOffset);
        float armKp = (f.attacking ? 460.0f : 310.0f) * (f.halfSword ? 1.25f : 1.0f) * staggerMult;
        applySpring(f.nodes[HAND_R], handTgt, armKp, 34.0f, dt);

        // Off-hand (HAND_L): snaps directly onto blade midpoint in Half-Sword stance!
        Vec2 offTgt = f.halfSword
            ? f.weapon.midPos()
            : v2add(f.nodes[CHEST].pos, {-static_cast<float>(f.facing) * 0.14f, 0.10f});
        float offKp = f.halfSword ? 520.0f * staggerMult : 140.0f;
        applySpring(f.nodes[HAND_L], offTgt, offKp, 28.0f, dt);
    }

    void solveConstraints(Fighter& f) {
        for (const auto& c : f.constraints) {
            auto& na = f.nodes[c.a];
            auto& nb = f.nodes[c.b];
            Vec2 delta = v2sub(nb.pos, na.pos);
            float d = v2len(delta);
            if (d <= EPS) continue;
            float invSum = na.invMass + nb.invMass;
            if (invSum <= EPS) continue;
            float corr = ((d - c.rest) / d) * c.stiffness;
            Vec2 offset = v2mul(delta, corr);
            na.pos = v2add(na.pos, v2mul(offset, na.invMass / invSum));
            nb.pos = v2sub(nb.pos, v2mul(offset, nb.invMass / invSum));
        }

        // Arena floor, raised center stone step & hard boundary walls (when ring-out disabled)
        float hardWall = level.ringOutEnabled ? (level.arenaHalfW + 3.2f) : (level.arenaHalfW - 0.16f);
        for (int i = 0; i < NODE_COUNT; ++i) {
            auto& n = f.nodes[i];
            float fy = floorAtX(n.pos.x) - ((i == FOOT_F || i == FOOT_B) ? 0.01f : 0.05f);
            if (n.pos.y > fy) {
                n.pos.y = fy;
                float vx = n.pos.x - n.prev.x;
                n.prev.x = n.pos.x - vx * ((i == FOOT_F || i == FOOT_B) ? 0.72f : 0.85f);
            }
            if (n.pos.x < -hardWall) {
                n.pos.x = -hardWall;
                if (n.prev.x < -hardWall) n.prev.x = -hardWall;
            } else if (n.pos.x > hardWall) {
                n.pos.x = hardWall;
                if (n.prev.x > hardWall) n.prev.x = hardWall;
            }
        }
    }

    void solveBodySeparation() {
        auto& p0 = fighters[0].nodes[PELVIS];
        auto& p1 = fighters[1].nodes[PELVIS];
        Vec2 diff = v2sub(p1.pos, p0.pos);
        diff.y *= 0.25f;
        float d = v2len(diff);
        constexpr float minDist = 0.62f;
        if (d < minDist && d > EPS) {
            float push = (minDist - d) * 0.45f;
            float nx = diff.x / d;
            p0.pos.x -= nx * push;
            p1.pos.x += nx * push;
            fighters[0].nodes[CHEST].pos.x -= nx * push * 0.45f;
            fighters[1].nodes[CHEST].pos.x += nx * push * 0.45f;
        }
    }

    void stepFighterWeapon(Fighter& f, float dt) {
        auto& w = f.weapon;
        w.handPos = f.nodes[HAND_R].pos;

        if (f.defeated) {
            // Limp blade gravity fall
            w.angVel += std::cos(w.angle) * 14.0f * dt;
            w.angVel *= 0.96f;
            w.angle = wrapAngle(w.angle + w.angVel * dt);
            return;
        }

        float err = angleDiff(w.angle, f.targetWeaponAngle);
        float stamFactor = 0.48f + 0.52f * (f.stamina / f.maxStamina);
        float stagFactor = (f.staggerTimer > 0.0f) ? 0.20f : 1.0f;
        float gripMult = f.halfSword ? 1.85f : 1.0f;
        float stanceMult = f.bracing ? 1.38f : (f.attacking ? 1.45f : 0.92f);

        float kp = 16.5f * gripMult * stanceMult * stamFactor * stagFactor;
        float kd = 2.65f * gripMult * (f.bracing ? 1.3f : 1.0f);
        float torque = err * kp - w.angVel * kd;

        // Slight gravity torque on heavy blade tip
        torque += std::cos(w.angle) * (w.mass * 0.45f);

        float maxTorque = (f.halfSword ? 18.0f : 12.5f) * stamFactor;
        torque = clampf(torque, -maxTorque, maxTorque);

        w.angVel += (torque / w.inertia) * dt;
        w.angVel = clampf(w.angVel, -24.0f, 24.0f);
        w.angle = wrapAngle(w.angle + w.angVel * dt);

        // Reaction tug back onto weapon arm for authentic mass feel
        Vec2 react = v2mul(w.edgeNormal(), -torque * 0.00055f);
        f.nodes[HAND_R].pos = v2add(f.nodes[HAND_R].pos, react);

        // Track tip speed for whoosh audio & trail coloring
        Vec2 handVel = v2mul(v2sub(w.handPos, w.prevHandPos), 1.0f / std::max(EPS, dt));
        float tipSpeed = v2len(w.pointVelocity(w.bladeLen, handVel));
        f.swingPeakSpeed = lerpf(f.swingPeakSpeed, tipSpeed, 12.0f * dt);
    }

    void resolvePendulumHits() {
        if (!pendulum.enabled) return;
        Vec2 bob = pendulum.bobPos();
        Vec2 bVel = pendulum.bobVel();
        for (auto& f : fighters) {
            for (int idx : {HEAD, CHEST, SPINE}) {
                auto& n = f.nodes[idx];
                Vec2 d = v2sub(n.pos, bob);
                float dist = v2len(d);
                float minD = pendulum.radius + 0.14f;
                if (dist < minD && dist > EPS) {
                    Vec2 nrm = v2mul(d, 1.0f / dist);
                    n.pos = v2add(bob, v2mul(nrm, minD));
                    n.prev = v2sub(n.prev, v2mul(nrm, 0.018f));
                    n.prev = v2sub(n.prev, v2mul(bVel, FIXED_DT * 0.55f));
                    f.poise = std::max(0.0f, f.poise - 12.0f);
                    f.staggerTimer = std::max(f.staggerTimer, 0.25f);
                    debugContacts.push_back({v2add(bob, v2mul(nrm, pendulum.radius)), nrm, false, 0.25f});
                }
            }
        }
    }

    void resolveWeaponBindCCD() {
        auto& f0 = fighters[0];
        auto& f1 = fighters[1];
        if (f0.defeated || f1.defeated) return;
        if (f0.weaponClashCooldown > 0.0f && f1.weaponClashCooldown > 0.0f) return;

        auto& w0 = f0.weapon;
        auto& w1 = f1.weapon;
        float radSum = w0.halfWidth + w1.halfWidth;

        // 4 intra-step linear sweeps to catch fast blade crosses cleanly
        for (int s = 1; s <= 4; ++s) {
            float alpha = static_cast<float>(s) / 4.0f;
            Vec2 p0 = v2lerp(w0.prevPommelPos(), w0.pommelPos(), alpha);
            Vec2 q0 = v2lerp(w0.prevTipPos(),    w0.tipPos(),    alpha);
            Vec2 p1 = v2lerp(w1.prevPommelPos(), w1.pommelPos(), alpha);
            Vec2 q1 = v2lerp(w1.prevTipPos(),    w1.tipPos(),    alpha);

            SegHit hit = closestPointsSegments(p0, q0, p1, q1);
            if (hit.dist <= radSum) {
                // Relative impact velocity at contact point
                Vec2 hv0 = v2mul(v2sub(w0.handPos, w0.prevHandPos), 1.0f / FIXED_DT);
                Vec2 hv1 = v2mul(v2sub(w1.handPos, w1.prevHandPos), 1.0f / FIXED_DT);
                float distFromH0 = hit.s * (w0.pommelLen + w0.bladeLen) - w0.pommelLen;
                float distFromH1 = hit.t * (w1.pommelLen + w1.bladeLen) - w1.pommelLen;
                Vec2 v0 = w0.pointVelocity(distFromH0, hv0);
                Vec2 v1 = w1.pointVelocity(distFromH1, hv1);
                float relSpd = v2len(v2sub(v0, v1));

                // Separate overlapping blades
                float pen = radSum - hit.dist + 0.008f;
                f0.nodes[HAND_R].pos = v2sub(f0.nodes[HAND_R].pos, v2mul(hit.normal, pen * 0.42f));
                f1.nodes[HAND_R].pos = v2add(f1.nodes[HAND_R].pos, v2mul(hit.normal, pen * 0.42f));

                // Forte (near guard) vs Foible (near tip) leverage calculation
                float fRatio0 = clampf(1.22f - hit.s * 0.72f, 0.45f, 1.25f);
                float fRatio1 = clampf(1.22f - hit.t * 0.72f, 0.45f, 1.25f);
                float lev0 = fRatio0 * w0.mass * (f0.halfSword ? 1.48f : 1.0f) * (f0.bracing ? 1.28f : 1.0f);
                float lev1 = fRatio1 * w1.mass * (f1.halfSword ? 1.48f : 1.0f) * (f1.bracing ? 1.28f : 1.0f);
                float levDiff = lev0 - lev1;

                int winner = -1;
                if (levDiff > 0.35f) winner = 0;
                else if (levDiff < -0.35f) winner = 1;

                // Angular deflection impulse (stronger bounce for loser!)
                float dir0 = v2dot(hit.normal, w0.edgeNormal()) >= 0.0f ? -1.0f : 1.0f;
                float dir1 = v2dot(hit.normal, w1.edgeNormal()) >= 0.0f ?  1.0f : -1.0f;
                float jBase = clampf(relSpd * 0.62f, 2.2f, 11.5f);

                w0.angVel = w0.angVel * 0.25f + dir0 * jBase * (winner == 0 ? 0.55f : 1.25f);
                w1.angVel = w1.angVel * 0.25f + dir1 * jBase * (winner == 1 ? 0.55f : 1.25f);

                if (relSpd > 2.2f) {
                    if (winner == 0) {
                        f0.parries++;
                        f0.bindAdvantage = 1.0f;
                        f1.bindAdvantage = -1.0f;
                        f1.poise = std::max(0.0f, f1.poise - 10.0f);
                    } else if (winner == 1) {
                        f1.parries++;
                        f1.bindAdvantage = 1.0f;
                        f0.bindAdvantage = -1.0f;
                        f0.poise = std::max(0.0f, f0.poise - 10.0f);
                    }
                    f0.bindTimer = f1.bindTimer = 0.28f;
                    f0.weaponClashCooldown = f1.weaponClashCooldown = 0.085f;
                    bindEvents.push_back({v2lerp(hit.c1, hit.c2, 0.5f), hit.normal, clampf(relSpd / 14.0f, 0.25f, 1.0f), winner});
                    debugContacts.push_back({v2lerp(hit.c1, hit.c2, 0.5f), hit.normal, true, 0.35f});
                }
                return;
            }
        }
    }

    void resolveBladeVsBodyCCD(int atkIdx, int defIdx) {
        auto& atk = fighters[atkIdx];
        auto& def = fighters[defIdx];
        if (atk.defeated || def.defeated) return;
        if (def.bodyHitCooldown > 0.0f) return;

        auto& w = atk.weapon;
        Vec2 handVel = v2mul(v2sub(w.handPos, w.prevHandPos), 1.0f / FIXED_DT);

        bool found = false;
        SegHit bestHit{};
        HitCapsule bestCap{};
        float bestPriority = -1.0f;
        Vec2 bestVel{};
        bool bestThrust = false;

        for (int s = 1; s <= 4; ++s) {
            float alpha = static_cast<float>(s) / 4.0f;
            Vec2 bp = v2lerp(w.prevHandPos, w.handPos, alpha); // only live blade portion damages
            Vec2 bt = v2lerp(w.prevTipPos(), w.tipPos(), alpha);

            for (const auto& cap : def.capsules) {
                Vec2 ca = v2lerp(cap.prevA, cap.a, alpha);
                Vec2 cb = v2lerp(cap.prevB, cap.b, alpha);
                SegHit hit = closestPointsSegments(bp, bt, ca, cb);
                if (hit.dist <= w.halfWidth + cap.radius) {
                    float distAlong = hit.s * w.bladeLen;
                    Vec2 bladeVel = w.pointVelocity(distAlong, handVel);
                    float speed = v2len(bladeVel);
                    if (speed < 2.1f) continue;

                    float edgeAlign = std::fabs(v2dot(v2norm(bladeVel), w.edgeNormal()));
                    float thrustAlign = std::max(0.0f, v2dot(v2norm(bladeVel), w.axis()));
                    bool isThrust = (hit.s > 0.72f && thrustAlign > edgeAlign * 0.85f && thrustAlign > 0.55f);

                    // Favor precision gap zones if multiple capsules clip simultaneously
                    float prio = (cap.mat == ZoneMat::PADDING_GAP ? 2.0f : 1.0f) + hit.s * 0.35f;
                    if (prio > bestPriority) {
                        bestPriority = prio;
                        found = true;
                        bestHit = hit;
                        bestCap = cap;
                        bestVel = bladeVel;
                        bestThrust = isThrust;
                    }
                }
            }
            if (found) break;
        }

        if (!found) return;

        float tipSpeed = v2len(bestVel);
        float edgeAlign = bestThrust
            ? std::max(0.0f, v2dot(v2norm(bestVel), w.axis()))
            : std::fabs(v2dot(v2norm(bestVel), w.edgeNormal()));
        float sweetSpot = 0.55f + 0.55f * smoothstepf(0.25f, 0.88f, bestHit.s);
        float effectiveAlign = clampf(edgeAlign, 0.15f, 1.0f);

        // Determine steel-plate deflection vs crisp gap / high-energy strike
        float kinetic = 0.5f * w.mass * (tipSpeed * tipSpeed) * sweetSpot * effectiveAlign;
        float plateThreshold = (28.0f * def.armorFactor) * (atk.halfSword && bestThrust ? 0.55f : 1.0f);
        bool deflected = (bestCap.mat == ZoneMat::STEEL_PLATE && !w.isWood && kinetic < plateThreshold)
                      || (w.isWood && kinetic < 16.0f);

        float zoneMult = 1.0f;
        float poiseMult = 1.0f;
        switch (bestCap.zone) {
            case HitZone::VISOR_HEAD:    zoneMult = 1.48f; poiseMult = 1.65f; break;
            case HitZone::GORGET_GAP:    zoneMult = 1.62f; poiseMult = 1.45f; break;
            case HitZone::ARM_WRIST:     zoneMult = 1.05f; poiseMult = 0.90f; break;
            case HitZone::THIGH_LEGS:    zoneMult = 0.88f; poiseMult = 1.35f; break;
            case HitZone::CUIRASS_PLATE: zoneMult = 0.72f; poiseMult = 1.00f; break;
        }

        if (bestThrust && atk.halfSword && bestCap.mat == ZoneMat::PADDING_GAP) {
            zoneMult *= 1.32f; // reward half-sword precision thrusts!
        }

        float dmg = deflected ? (1.6f + kinetic * 0.04f) : clampf(kinetic * 0.42f * zoneMult, 5.0f, 44.0f);
        float pDmg = deflected ? 6.0f : clampf(kinetic * 0.52f * poiseMult, 8.0f, 46.0f);
        if (w.isWood) { dmg *= 0.82f; pDmg *= 1.15f; }

        def.integrity = std::max(0.0f, def.integrity - dmg);
        def.poise = std::max(0.0f, def.poise - pDmg);
        bool brokePosture = false;
        if (def.poise <= 0.0f && def.staggerTimer <= 0.05f) {
            def.staggerTimer = 0.72f;
            def.poise = def.maxPoise * 0.35f;
            brokePosture = true;
        } else if (!deflected) {
            def.staggerTimer = std::max(def.staggerTimer, 0.14f);
        }

        def.hitFlashTimer = deflected ? 0.11f : 0.22f;
        def.lastZone = bestCap.zone;
        def.lastZoneTimer = 0.95f;
        def.bodyHitCooldown = deflected ? 0.16f : 0.24f;

        if (deflected) {
            atk.deflectsTaken++;
            // Bounce attacking blade off curved steel plate!
            w.angVel *= -0.58f;
            w.angVel += (v2dot(bestHit.normal, w.edgeNormal()) > 0.0f ? -4.2f : 4.2f);
        } else {
            atk.cleanHits++;
            def.hitsTaken++;
            if (bestCap.mat == ZoneMat::PADDING_GAP) atk.gapHits++;
            w.angVel *= 0.32f; // realistic impact follow-through drag
        }

        // Physical knockback impulse straight into impacted body region
        Vec2 pushDir = v2norm(bestVel, {static_cast<float>(atk.facing), 0.0f});
        float knock = deflected ? 0.008f : clampf(kinetic * 0.00048f, 0.012f, 0.048f);
        for (int nId : {PELVIS, SPINE, CHEST}) {
            def.nodes[nId].prev = v2sub(def.nodes[nId].prev, v2mul(pushDir, knock));
        }

        StrikeEvent ev{};
        ev.point = v2lerp(bestHit.c1, bestHit.c2, 0.5f);
        ev.normal = v2neg(bestHit.normal);
        ev.attacker = atkIdx;
        ev.defender = defIdx;
        ev.zone = bestCap.zone;
        ev.mat = bestCap.mat;
        ev.damage = dmg;
        ev.poiseDamage = pDmg;
        ev.tipSpeed = tipSpeed;
        ev.edgeAlign = effectiveAlign;
        ev.deflected = deflected;
        ev.isThrust = bestThrust;
        ev.isWood = w.isWood;
        ev.brokePosture = brokePosture;
        strikeEvents.push_back(ev);
        debugContacts.push_back({ev.point, ev.normal, false, 0.42f});
    }

    void updateTrail(Fighter& f, float dt) {
        Vec2 tip = f.weapon.tipPos();
        Vec2 base = v2lerp(f.weapon.handPos, tip, 0.38f);
        Vec2 hv = v2mul(v2sub(f.weapon.handPos, f.weapon.prevHandPos), 1.0f / std::max(EPS, dt));
        float spd = v2len(f.weapon.pointVelocity(f.weapon.bladeLen, hv));
        f.trail.push_back({base, tip, spd, 0.0f});
        if (f.trail.size() > 38) f.trail.erase(f.trail.begin());
        for (auto& s : f.trail) s.age += dt;
        while (!f.trail.empty() && f.trail.front().age > 0.14f) {
            f.trail.erase(f.trail.begin());
        }
    }
};

inline std::string defaultLevelsJson() {
    return R"({
  "version": 1,
  "levels": [
    {
      "id": 1, "title": "I · The Wooden List", "subtitle": "Learn edge alignment, spacing, and clean binds.",
      "opponent": "Feder Squire", "arena_half_w": 5.4, "step_half_w": 0.0, "step_height": 0.0,
      "pendulum": false, "ringout_enabled": false, "enemy_integrity": 75, "enemy_poise": 70,
      "enemy_blade_len": 0.96, "enemy_pommel_len": 0.24, "enemy_weapon_mass": 1.35, "enemy_wood": true,
      "enemy_armor_factor": 0.45, "ai_reaction": 0.42, "ai_aggression": 0.42, "ai_feint_rate": 0.12,
      "ai_halfsword_rate": 0.10, "ai_parry_skill": 0.40, "par_time": 18, "rank_s": 10.5, "rank_a": 16, "rank_b": 25
    },
    {
      "id": 2, "title": "II · Iron Footwork", "subtitle": "Control the raised center stone and read overhead winds.",
      "opponent": "List Sentinel", "arena_half_w": 4.9, "step_half_w": 1.35, "step_height": 0.18,
      "pendulum": false, "ringout_enabled": true, "enemy_integrity": 95, "enemy_poise": 85,
      "enemy_blade_len": 1.02, "enemy_pommel_len": 0.24, "enemy_weapon_mass": 1.60, "enemy_wood": false,
      "enemy_armor_factor": 0.72, "ai_reaction": 0.30, "ai_aggression": 0.56, "ai_feint_rate": 0.24,
      "ai_halfsword_rate": 0.22, "ai_parry_skill": 0.56, "par_time": 20, "rank_s": 12, "rank_a": 19, "rank_b": 29
    },
    {
      "id": 3, "title": "III · The Half-Sword Gate", "subtitle": "Wide cuts bounce off heavy plate. Bind and thrust the gorget gap.",
      "opponent": "Plate Warden", "arena_half_w": 4.4, "step_half_w": 0.0, "step_height": 0.0,
      "pendulum": false, "ringout_enabled": true, "enemy_integrity": 115, "enemy_poise": 110,
      "enemy_blade_len": 1.08, "enemy_pommel_len": 0.26, "enemy_weapon_mass": 1.95, "enemy_wood": false,
      "enemy_armor_factor": 1.0, "ai_reaction": 0.23, "ai_aggression": 0.62, "ai_feint_rate": 0.30,
      "ai_halfsword_rate": 0.52, "ai_parry_skill": 0.68, "par_time": 24, "rank_s": 14.5, "rank_a": 22, "rank_b": 34
    },
    {
      "id": 4, "title": "IV · Narrow Bridge", "subtitle": "Aggressive feinter on a tight ring-out platform.",
      "opponent": "Foil Tactician", "arena_half_w": 3.5, "step_half_w": 0.90, "step_height": 0.14,
      "pendulum": false, "ringout_enabled": true, "enemy_integrity": 100, "enemy_poise": 90,
      "enemy_blade_len": 0.98, "enemy_pommel_len": 0.22, "enemy_weapon_mass": 1.45, "enemy_wood": false,
      "enemy_armor_factor": 0.80, "ai_reaction": 0.16, "ai_aggression": 0.78, "ai_feint_rate": 0.52,
      "ai_halfsword_rate": 0.45, "ai_parry_skill": 0.76, "par_time": 22, "rank_s": 13, "rank_a": 20, "rank_b": 31
    },
    {
      "id": 5, "title": "V · The Counterweight", "subtitle": "Heavy pole-mass strikes under a swinging arena pendulum.",
      "opponent": "Iron Breaker", "arena_half_w": 4.5, "step_half_w": 1.15, "step_height": 0.20,
      "pendulum": true, "ringout_enabled": true, "enemy_integrity": 140, "enemy_poise": 135,
      "enemy_blade_len": 1.18, "enemy_pommel_len": 0.30, "enemy_weapon_mass": 2.75, "enemy_wood": false,
      "enemy_armor_factor": 1.05, "ai_reaction": 0.20, "ai_aggression": 0.72, "ai_feint_rate": 0.34,
      "ai_halfsword_rate": 0.28, "ai_parry_skill": 0.74, "par_time": 28, "rank_s": 16.5, "rank_a": 25, "rank_b": 39
    },
    {
      "id": 6, "title": "VI · Grandmaster of the Arc", "subtitle": "Peak active-bind AI. Perfect spacing or yield the list.",
      "opponent": "Grandmaster Vael", "arena_half_w": 4.0, "step_half_w": 1.10, "step_height": 0.16,
      "pendulum": true, "ringout_enabled": true, "enemy_integrity": 150, "enemy_poise": 140,
      "enemy_blade_len": 1.10, "enemy_pommel_len": 0.27, "enemy_weapon_mass": 1.90, "enemy_wood": false,
      "enemy_armor_factor": 1.08, "ai_reaction": 0.11, "ai_aggression": 0.85, "ai_feint_rate": 0.58,
      "ai_halfsword_rate": 0.56, "ai_parry_skill": 0.89, "par_time": 32, "rank_s": 19, "rank_a": 29, "rank_b": 44
    }
  ]
})";
}

} // namespace ia
