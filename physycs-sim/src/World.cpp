#include "World.h"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <variant>
#include <fstream>

#include "Body.h"
#include "Collision.h"
#include "PhysycsMath.h"

using json = nlohmann::json;

constexpr float SLOP = 0.5f;  // защита от дрожани€ (когда тело будет сто€ть на
                              // полу, без этого параметра будет дрожание)
constexpr float CORRECTION_PERCENT =
    0.3f;  // — этим параметром выталкивание будет более плавным. Ќужно дл€
           // столкновени€ большого количества тел, чтобы не создавать лишних
           // коллизий

constexpr int ITERATIONS = 10;  // ƒл€ корректного разрешени€ столкновени€
                                // цепочки тел нужно несколько итераций

constexpr float MIN_FEATURE_SIZE = 10.0f;
constexpr int MAX_SUBSTEPS = 30;

constexpr float V_THRESHOLD = 10.0f;

void World::addBody(const Body& b) { bodies.push_back(b); }

void World::addSpring(const Spring& s) { springs.push_back(s); }

void World::step(float dt) {
    float maxSpeed = 0.0f;

    for (Body& b : bodies) {
        maxSpeed = std::max(maxSpeed, b.velocity.length());
    }

    float maxPath = maxSpeed * dt;
    int k = 1;
    if (maxPath > MIN_FEATURE_SIZE) {
        k = static_cast<int>(ceil(maxPath / MIN_FEATURE_SIZE));
        k = std::min(k, MAX_SUBSTEPS);
    }

    float subDt = dt / static_cast<float>(k);
    for (int i = 0; i < k; i++) {
        stepInternal(subDt);
    }

    // for (Body& b : bodies) {
    //     b.acceleration = {0.0f, 0.0f};
    // }
}

void World::stepInternal(float dt) {
    for (const Spring& s : springs) {
        bodies[s.getTetheredBody()].applyForce(
            bodies[s.getTetheredBody()].computePower(s));
    }

    for (Body& b : bodies) {
        if (!b.dragged) {
            b.integrate(dt, gravity);
        }

        b.acceleration = {0.0f, 0.0f};
    }

    contacts.clear();

    for (int i = 0; i < bodies.size(); i++) {
        for (int j = i + 1; j < bodies.size(); j++) {
            Manifold m;
            auto* ca = std::get_if<CircleShape>(&bodies[i].shape);
            auto* cb = std::get_if<CircleShape>(&bodies[j].shape);
            auto* ba = std::get_if<BoxShape>(&bodies[i].shape);
            auto* bb = std::get_if<BoxShape>(&bodies[j].shape);
            if (ca && cb && Collision::circleCircle(bodies[i], bodies[j], m)) {
                m.a = i;
                m.b = j;
                m.computeTangent();
                contacts.push_back(m);
            } else if ((ca && bb || cb && ba) &&
                       Collision::circleBox(bodies[i], bodies[j], m)) {
                m.a = i;
                m.b = j;
                m.computeTangent();
                contacts.push_back(m);
            } else if (ba && bb && Collision::boxBox(bodies[i], bodies[j], m)) {
                m.a = i;
                m.b = j;
                m.computeTangent();
                contacts.push_back(m);
            }
        }
    }

    for (Manifold& contact : contacts) {
        const Body& a = bodies[contact.a];
        const Body& b = bodies[contact.b];

        float restitution = std::min(a.restitution, b.restitution);

        for (ContactPoint& point : contact.points) {
            Vec2 rA = point.position - a.position;
            Vec2 rB = point.position - b.position;

            Vec2 vRotA;
            Vec2 vRotB;

            computeRot(vRotA, vRotB, a.angularVelocity, b.angularVelocity, rA,
                       rB);

            Vec2 vap = a.velocity + vRotA;
            Vec2 vbp = b.velocity + vRotB;

            float initialVn = contact.normal.dot(vbp - vap);

            point.targetNormalVelocity =
                initialVn < -V_THRESHOLD ? -restitution * initialVn : 0.0f;
        }
    }

    for (int i = 0; i < ITERATIONS; i++) {
        for (Manifold& contact : contacts) {
            resolveContact(contact);
        }
        // resolveContact(contact);
    }

    for (const Manifold& contact : contacts) {
        Body& a = bodies[contact.a];
        Body& b = bodies[contact.b];

        float invMassSum = a.invMass + b.invMass;
        // ≈сли оба тела статические, то дальнейша€ обработка не имеет смысла
        if (invMassSum == 0) {
            continue;
        }

        float maxPenetration = 0.0f;
        for (const ContactPoint& point : contact.points) {
            maxPenetration = std::max(maxPenetration, point.penetration);
        }

        // correction - защита от дрожани€ и лишних коллизий при групповом
        // столкновении
        float correction =
            std::max(maxPenetration - SLOP, 0.0f) * CORRECTION_PERCENT;
        correction /= invMassSum;

        a.position -= contact.normal * correction * a.invMass;
        b.position += contact.normal * correction * b.invMass;
    }
}

void World::reset() { setupScene(); }

void World::setupScene() {
    springs.clear();
    bodies.clear();
    contacts.clear();

    bodies.emplace_back(Vec2{500, 720}, Vec2{400, 20}, 0,
                        sf::Color(80, 80, 80));
    bodies.emplace_back(Vec2{500, 0}, Vec2{400, 20}, 0, sf::Color(80, 80, 80));
    bodies.emplace_back(Vec2{80, 360}, Vec2{20, 380}, 0, sf::Color(80, 80, 80));
    bodies.emplace_back(Vec2{920, 360}, Vec2{20, 380}, 0,
                        sf::Color(80, 80, 80));

    // “онка€ стена дл€ теста туннелировани€ (6 px толщиной)
    bodies.emplace_back(Vec2{800, 360}, Vec2{3, 150}, 0,
                        sf::Color(150, 150, 150));

    const float R = 25.f;
    const float rowH = R * 1.7320508f;

    // “ест 1: пирамида из 10 шаров
    //{
    //    const float baseY = 665.f;
    //    const float baseX = 400.f;
    //    for (int row = 0; row < 4; row++) {
    //        int count = 4 - row;
    //        float y = baseY - row * rowH;
    //        float x = baseX + row * R;
    //        for (int i = 0; i < count; i++) {
    //            Body ball(Vec2{x, y}, R, 5.f, sf::Color(220, 220, 255));
    //            ball.restitution = 0.0f;
    //            bodies.push_back(ball);
    //        }
    //    }
    //}

    // “ест 2 : вертикальна€ колонна из 5 шаров

    // for (int i = 0; i < 5; i++) {
    //     bodies.emplace_back(Vec2{950.f, 665.f - 50.f * i}, R, 5.f,
    //                         sf::Color(100, 200, 255));
    // }

    // “ест 3: быстро лет€щие тела
    //{
    //    Body fastA(Vec2{230, 300}, 15, 1, sf::Color::Red);
    //    fastA.velocity = {5000.f, 0.f};
    //    fastA.angularVelocity = 5.0f;
    //    bodies.push_back(fastA);
    //    Body fastB(Vec2{250, 420}, 15, 1, sf::Color(255, 100, 100));
    //    fastB.velocity = {5000.f, 0.f};
    //    bodies.push_back(fastB);
    //}

    // “ест 4: эталон Ч свободное падение ---
    // bodies.emplace_back(Vec2{1150, 100}, 20, 5, sf::Color(255, 200, 100));

    Body b(Vec2(300, 680), 20, 5, sf::Color::White);
    b.velocity = {300, 0};
    b.angularVelocity = 0;
    b.restitution = 0;
    bodies.push_back(b);

    Body p(Vec2(500, 400), Vec2(200, 10), 0, sf::Color::White);
    p.angleOfRotation = 30;
    p.angularVelocity = 0;
    bodies.push_back(p);
}

void World::resolveContact(Manifold& contact) {
    Body& a = bodies[contact.a];
    Body& b = bodies[contact.b];

    for (ContactPoint& contactPoint : contact.points) {
        Vec2 rA = contactPoint.position - a.position;
        Vec2 rB = contactPoint.position - b.position;

        Vec2 vRotA;
        Vec2 vRotB;

        computeRot(vRotA, vRotB, a.angularVelocity, b.angularVelocity, rA, rB);

        Vec2 va = a.velocity + vRotA;
        Vec2 vb = b.velocity + vRotB;

        Vec2 vRel = vb - va;
        float vn = contact.normal.dot(vRel);

        float raxn = rA.cross(contact.normal);
        float rbxn = rB.cross(contact.normal);
        float raxt = rA.cross(contact.tangent);
        float rbxt = rB.cross(contact.tangent);

        float kn = a.invMass + b.invMass + a.invMomentOfInertia * raxn * raxn +
                   b.invMomentOfInertia * rbxn * rbxn;
        float kt = a.invMass + b.invMass + a.invMomentOfInertia * raxt * raxt +
                   b.invMomentOfInertia * rbxt * rbxt;

        if (kt + kn == 0) {
            return;
        }

        if (kn > 0) {
            float deltaNormalImpulse =
                (contactPoint.targetNormalVelocity - vn) / kn;
            float oldNI = contactPoint.normalImpulse;
            float newNI = std::max(0.0f, oldNI + deltaNormalImpulse);
            deltaNormalImpulse = newNI - oldNI;
            Vec2 vectorImpulseN = contact.normal * deltaNormalImpulse;
            a.angularVelocity -=
                a.invMomentOfInertia * (rA.cross(vectorImpulseN));
            b.angularVelocity +=
                b.invMomentOfInertia * (rB.cross(vectorImpulseN));
            contactPoint.normalImpulse = newNI;

            computeRot(vRotA, vRotB, a.angularVelocity, b.angularVelocity, rA,
                       rB);

            a.velocity -= contact.normal * deltaNormalImpulse * a.invMass;
            b.velocity += contact.normal * deltaNormalImpulse * b.invMass;
        }

        if (kt > 0) {
            vRel = (b.velocity + vRotB) - (a.velocity + vRotA);

            float vt = contact.tangent.dot(vRel);
            float friction = sqrt(a.friction * b.friction);
            float deltaTangentImpulse = -vt / kt;
            float oldTI = contactPoint.tangentImpulse;
            float L = friction * contactPoint.normalImpulse;
            float newTI = std::clamp(oldTI + deltaTangentImpulse, -L, L);
            deltaTangentImpulse = newTI - oldTI;
            Vec2 vectorImpulseT = contact.tangent * deltaTangentImpulse;
            a.angularVelocity -=
                a.invMomentOfInertia * (rA.cross(vectorImpulseT));
            b.angularVelocity +=
                b.invMomentOfInertia * (rB.cross(vectorImpulseT));
            contactPoint.tangentImpulse = newTI;

            a.velocity -= contact.tangent * deltaTangentImpulse * a.invMass;
            b.velocity += contact.tangent * deltaTangentImpulse * b.invMass;
        }
    }
}

float World::kineticEnergy() const {
    float kineticEnergy = 0;
    for (const Body& body : bodies) {
        if (body.invMass > 0) {
            kineticEnergy += 0.5f * body.velocity.lengthSquared() * body.mass +
                             0.5 * body.momentOfInertia * body.angularVelocity *
                                 body.angularVelocity;
        }
    }
    return kineticEnergy;
}

bool World::containsPoint(int bodyIdx, Vec2 point) const {
    const Body& body = bodies[bodyIdx];
    const Vec2 delta = point - body.position;

    if (const auto* c = std::get_if<CircleShape>(&body.shape)) {
        return delta.dot(delta) <= c->radius * c->radius;
    }

    if (const auto* b = std::get_if<BoxShape>(&body.shape)) {
        Vec2 deltaRot = delta.rotated(-body.angleOfRotation);
        return std::abs(deltaRot.x) <= b->halfExtents.x &&
               std::abs(deltaRot.y) <= b->halfExtents.y;
    }

    return false;
}

void World::removeBody(int index) {
    if (index < 0 || index >= static_cast<int>(bodies.size())) {
        return;
    }

    std::erase_if(springs, [index](const Spring& spring) {
        return spring.getTetheredBody() == index;
    });

    bodies.erase(bodies.begin() + index);

    for (Spring& spring : springs) {
        int id = spring.getTetheredBody();
        if (id > index) {
            spring.setTetheredBodyIndex(id - 1);
        }
    }

    selectedBodyIndex = -1;
    contacts.clear();
}

void World::save(const std::string& path) const {
    json scene = json::object();
    scene["gravity"]["x"] = gravity.x;
    scene["gravity"]["y"] = gravity.y;

    scene["bodies"] = json::array();
    for (const Body& body : bodies) {
        auto* c = std::get_if<CircleShape>(&body.shape);
        auto* b = std::get_if<BoxShape>(&body.shape);

        json item = json::object();
        item["angle"] = body.angleOfRotation;
        item["angularV"] = body.angularVelocity;
        item["color"]["r"] = body.color.r;
        item["color"]["g"] = body.color.g;
        item["color"]["b"] = body.color.b;
        item["color"]["a"] = body.color.a;
        item["m"] = body.mass;
        item["v"]["x"] = body.velocity.x;
        item["v"]["y"] = body.velocity.y;
        item["restitution"] = body.restitution;
        item["friction"] = body.friction;
        item["pos"]["x"] = body.position.x;
        item["pos"]["y"] = body.position.y;

        if (c) {
            item["shape"] = "circle";
            item["r"] = c->radius;
        } else if (b) {
            item["shape"] = "box";
            item["he"]["x"] = b->halfExtents.x;
            item["he"]["y"] = b->halfExtents.y;
        }

        scene["bodies"].push_back(item);
    }

    std::ofstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open scene file");
    }

    file << scene.dump(4);
    if (!file) {
        throw std::runtime_error("Cannot write scene file");
    }

    file.close();
}

void World::load(const std::string& path) {
    std::vector<Body> loadedBodies;
    Vec2 loadedGravity;
    springs.clear();

    std::ifstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open scene file");
    }

    json data;
    file >> data;

    loadedGravity.x = data.at("gravity").at("x").get<float>();
    loadedGravity.y = data.at("gravity").at("y").get<float>();

    const json& bodiesJson = data.at("bodies");
    loadedBodies.reserve(bodiesJson.size());
    if (!bodiesJson.is_array()) {
        throw std::runtime_error("bodies must be an array");
    }

    for (const json& bodyJson : bodiesJson) {
        Body body;
        body.position.x = bodyJson.at("pos").at("x").get<float>();
        body.position.y = bodyJson.at("pos").at("y").get<float>();

        body.angleOfRotation = bodyJson.at("angle").get<float>();
        body.angularVelocity = bodyJson.at("angularV").get<float>();

        body.velocity.x = bodyJson.at("v").at("x").get<float>();
        body.velocity.y = bodyJson.at("v").at("y").get<float>();

        body.color.a = bodyJson.at("color").at("a").get<std::uint8_t>();
        body.color.r = bodyJson.at("color").at("r").get<std::uint8_t>();
        body.color.g = bodyJson.at("color").at("g").get<std::uint8_t>();
        body.color.b = bodyJson.at("color").at("b").get<std::uint8_t>();

        body.friction = bodyJson.at("friction").get<float>();
        body.restitution = bodyJson.at("restitution").get<float>();

        std::string shapeTxt = bodyJson.at("shape").get<std::string>();
        if (shapeTxt == "circle") {
            float radius = bodyJson.at("r").get<float>();
            body.shape = CircleShape(radius);
        } else if (shapeTxt == "box") {
            float heX = bodyJson.at("he").at("x").get<float>();
            float heY = bodyJson.at("he").at("y").get<float>();
            body.shape = BoxShape({heX, heY});
        } else {
            throw std::runtime_error("Unknown body shape");
        }

        float mass = bodyJson.at("m").get<float>();
        body.setMass(mass);

        loadedBodies.push_back(body);
    }

    file.close();

    bodies = loadedBodies;
    gravity = loadedGravity;
    selectedBodyIndex = -1;
}

void World::writeCSV(std::ofstream &file, double simTime) const {
    for (int i = 0; i < bodies.size(); i++) {
        file << simTime << "," << i << "," << bodies[i].position.x << ","
             << bodies[i].position.y << "," << bodies[i].velocity.x << ","
             << bodies[i].velocity.y << "," << bodies[i].angleOfRotation << ","
             << bodies[i].angularVelocity << "," << bodies[i].mass << ","
             << bodies[i].momentOfInertia << "\n";
    }
}