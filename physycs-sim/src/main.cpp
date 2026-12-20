#include <imgui-SFML.h>
#include <imgui.h>

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <variant>

#include "Body.h"
#include "Camera2D.h"
#include "CollisionTests.h"
#include "Manifold.h"
#include "Renderer.h"
#include "Vec2.h"
#include "Vec2Tests.h"
#include "World.h"

int WinMain() {
#ifdef _DEBUG
    testVec2();
    testCollision();
#endif

    Renderer renderer(1280, 720, "physics simulator", 60);
    sf::Clock clock;
    float smoothedFps = 0;

    std::filesystem::create_directories("saves");

    World world;
    world.gravity = {0, 500};
    world.setupScene();

    const float FIXED_DT = 1.0f / 120.0f;  // 120 Гц физика
    const int MAX_STEPS = 5;
    float accumulator = 0.f;

    bool debugDraw = false;
    bool pause = false;
    bool grid = false;

    bool isAiming = false;  // режим прицеивания при создании тела
    int draggedBodyIndex = -1;
    Vec2 dragOffset{};

    Vec2 aimStartPos;
    Vec2 winStartPos;
    Vec2 winStartDragPos;
    bool isPanning = false;
    bool writeCsv = false;

    Tools tools;

    Spring spring;
    int step = 1;

    double simulationTime = 0.0l;
    int recordedSteps = 0;

    std::ofstream data("simulation.csv");

    while (renderer.isOpen()) {
        Input in = renderer.pollEvent(tools);

        if (in.toggleDebug) {
            debugDraw = !debugDraw;
        }

        if (in.togglePause) {
            pause = !pause;
        }

        if (in.toggleGtid) {
            grid = !grid;
        }

        if (in.toggleUI) {
            renderer.showUI = !renderer.showUI;
        }

        if (in.reset) {
            world.reset();
        }

        const bool canUseScene = renderer.isMouseInScene();

        if (canUseScene && in.selectQuery) {
            world.selectedBodyIndex = -1;

            // Так как тела рисуются с начала массива к концу, то тела i + n
            // могут перекрывать тела i. Поэтому цикл с конца
            for (int i = static_cast<int>(world.bodies.size()) - 1; i >= 0;
                 --i) {
                if (world.containsPoint(i, in.mouseWorldPos)) {
                    world.selectedBodyIndex = i;
                    break;
                }
            }
        }

        if (draggedBodyIndex != world.selectedBodyIndex) {
            draggedBodyIndex = -1;
        }

        if (in.mousePressed && canUseScene) {
            const int idx = world.selectedBodyIndex;

            if (tools.getMove() && idx >= 0 &&
                world.containsPoint(idx, in.mouseWorldPos)) {
                draggedBodyIndex = idx;
                dragOffset = in.mouseWorldPos - world.bodies[idx].position;
                world.bodies[idx].drag();
                isAiming = false;
            } else if (renderer.IsSelect() && tools.getCreate()) {
                isAiming = true;
                aimStartPos = in.mouseWorldPos;
            } else if (tools.getSpring()) {
                if (step == 1) {
                    spring = renderer.GetSpringForCreate();
                    step++;
                    spring.setAttacmentPoint(in.mouseWorldPos);
                } else if (step == 2) {
                    int bodyId = -1;

                    for (int i = static_cast<int>(world.bodies.size()) - 1;
                         i >= 0; --i) {
                        if (world.containsPoint(i, in.mouseWorldPos)) {
                            bodyId = i;
                            break;
                        }
                    }

                    if (bodyId != -1) {
                        spring.setTetheredBody(world.bodies[bodyId], bodyId);
                        world.addSpring(spring);
                    }

                    step = 1;
                    Spring s;
                    spring = s;
                }
            }
        }

        if (isAiming && in.rotationE) {
            renderer.rotE();
        }

        if (isAiming && in.rotationQ) {
            renderer.rotQ();
        }

        if (draggedBodyIndex >= 0 && canUseScene) {
            world.bodies[draggedBodyIndex].position =
                in.mouseWorldPos - dragOffset;

            if (in.rotationE) {
                world.bodies[draggedBodyIndex].angleOfRotation += 0.05f;
            }

            if (in.rotationQ) {
                world.bodies[draggedBodyIndex].angleOfRotation -= 0.05f;
            }
        }

        if (in.mouseReleased) {
            if (isAiming && canUseScene) {
                Body newBody = renderer.GetBodyForCreate();
                newBody.position = aimStartPos;

                const Vec2 dragVec = in.mouseWorldPos - aimStartPos;
                newBody.velocity = dragVec * 2.0f;

                world.addBody(newBody);
            }

            if (draggedBodyIndex != -1) {
                world.bodies[draggedBodyIndex].dragged = false;
            }

            draggedBodyIndex = -1;
            isAiming = false;
        }

        if (in.middleMousePressed && canUseScene) {
            winStartDragPos = in.mouseWorldPos;
            isPanning = true;
        }

        if (in.middleMouseDown && isPanning) {
            Vec2 offset = in.mouseWorldPos - winStartDragPos;
            renderer.getCamera().move({-offset.x, -offset.y});
        }

        if (in.middleMouseReleased) {
            isPanning = false;
        }

        if (in.scrollDelta && canUseScene) {
            renderer.getCamera().zoomAt(in.scrollDelta);
        }

        // if (pause && draggedBodyIndex != 1) {
        //     world.bodies[draggedBodyIndex].position =
        //         in.mouseWorldPos - dragOffset;
        // }

        sf::Time elapsed = clock.restart();
        if (elapsed.asMicroseconds() <= 0) {
            elapsed = sf::microseconds(1);
        }

        float frameDt = std::min(elapsed.asSeconds(), 0.25f);
        if (frameDt > 0.25f) frameDt = 0.25f;

        if (!pause) {
            accumulator += frameDt;

            int steps = 0;
            while (accumulator >= FIXED_DT && steps < MAX_STEPS) {
                world.step(FIXED_DT);
                simulationTime += FIXED_DT;
                if (writeCsv) {
                    recordedSteps++;
                    world.writeCSV(data, simulationTime);
                }
                accumulator -= FIXED_DT;
                ++steps;
            }

            if (steps >= MAX_STEPS) {
                accumulator = std::fmod(accumulator, FIXED_DT);
            }

        } else if (in.stepOnce) {
            world.step(FIXED_DT);
            simulationTime += FIXED_DT;
            if (writeCsv) {
                recordedSteps++;
                world.writeCSV(data, simulationTime);
            }
        }

        float instantFps = 1.f / frameDt;
        smoothedFps = smoothedFps * 0.9f + instantFps * 0.1f;

        renderer.beginFrame(elapsed);

        if (renderer.showUI) {
            renderer.drawImGuiPanel(pause, debugDraw, world, grid, FIXED_DT,
                                    writeCsv, simulationTime, recordedSteps,
                                    tools);
            Body *selectedBody = world.selectedBodyIndex != -1
                                     ? &world.bodies[world.selectedBodyIndex]
                                     : nullptr;
            if (renderer.drawBodyInspector(selectedBody)) {
                world.removeBody(world.selectedBodyIndex);
                selectedBody = nullptr;
            }
            renderer.drawStatPanel(smoothedFps, world.bodies.size(),
                                   world.contacts.size(),
                                   world.kineticEnergy());
        }

        if (grid) {
            renderer.drawGrid();
        }

        if (isAiming) {
            Body newBody = renderer.GetBodyForCreate();

            auto *c = std::get_if<CircleShape>(&newBody.shape);
            auto *b = std::get_if<BoxShape>(&newBody.shape);

            if (c) {
                renderer.drawCircle(aimStartPos, c->radius, newBody.color);
            } else if (b) {
                renderer.drawBox(aimStartPos, b->halfExtents, newBody.color,
                                 newBody.angleOfRotation);
            }

            renderer.drawArrow(aimStartPos, in.mouseWorldPos, 15.f,
                               sf::Color::Green);
        }

        if (tools.getSpring() && step == 2) {
            renderer.drawLine(spring.getAttachmentPoint(), in.mouseWorldPos,
                              sf::Color::White);
        }

        for (int i = 0; i < world.bodies.size(); i++) {
            const Body &body = world.bodies[i];
            const bool highlighted = i == world.selectedBodyIndex;
            std::visit(
                [&](auto &&arg) {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, CircleShape>) {
                        renderer.drawCircle(body.position, arg.radius,
                                            body.color, highlighted);
                    } else if constexpr (std::is_same_v<T, BoxShape>) {
                        renderer.drawBox(body.position, arg.halfExtents,
                                         body.color, body.angleOfRotation,
                                         highlighted);
                    }
                },
                body.shape);

            if (debugDraw) {
                renderer.drawLine(body.position,
                                  body.position + body.velocity * 0.1f,
                                  sf::Color::Red);
            }
        }

        for (const Spring &spring : world.springs) {
            renderer.drawSpring(spring.getAttachmentPoint(),
                                world.bodies[spring.getTetheredBody()].position,
                                sf::Color::White);
        }

        if (debugDraw) {
            constexpr float MAX_PENETRATION = 50.0f;
            constexpr float SCALE = 2.f;
            constexpr float HEAD_LEN = 10.f;
            constexpr float MIN_VISIBLE = 3.f;

            for (const Manifold &m : world.contacts) {
                const Body &a = world.bodies[m.a];
                const Body &b = world.bodies[m.b];

                float maxPenetration = 0.0f;
                for (const ContactPoint &point : m.points) {
                    maxPenetration =
                        std::max(point.penetration, maxPenetration);
                }
                float t =
                    std::clamp(maxPenetration / MAX_PENETRATION, 0.f, 1.f);
                sf::Color color(255, static_cast<std::uint8_t>(255 * (1.f - t)),
                                0);
                renderer.drawLine(a.position, b.position, color);

                for (const ContactPoint &point : m.points) {
                    Vec2 pointOfContact = point.position;
                    renderer.drawPoint(pointOfContact, 2.0f, sf::Color::Red);

                    float arrowLen = point.penetration * SCALE;
                    if (arrowLen < MIN_VISIBLE) continue;

                    Vec2 end = pointOfContact + m.normal * arrowLen;
                    renderer.drawArrow(pointOfContact, end, HEAD_LEN,
                                       sf::Color::Cyan);
                }
            }

            for (const Body &body : world.bodies) {
                // Линия для отбражения вращения
                auto *c = std::get_if<CircleShape>(&body.shape);
                if (c) {
                    Vec2 endPos =
                        body.position + Vec2(cos(body.angleOfRotation),
                                             sin(body.angleOfRotation)) *
                                            c->radius;
                    renderer.drawLine(body.position, endPos, sf::Color::Blue);
                }
            }
        }

        renderer.endFrame();
    }

    return 0;
}