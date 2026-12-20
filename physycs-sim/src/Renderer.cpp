#include "Renderer.h"

#include <imgui-SFML.h>
#include <imgui.h>

#include <algorithm>
#include <numbers>
#include <stdexcept>
#include <variant>

Renderer::Renderer(unsigned int width, unsigned int height,
                   const std::string &title, unsigned int fpsLimit)
    : font(), window(sf::VideoMode({width, height}), title) {
    window.setFramerateLimit(fpsLimit);

    if (!ImGui::SFML::Init(window)) {
        throw std::runtime_error("ImGui initialization failed");
    }

    assert(ImGui::GetCurrentContext() != nullptr &&
           "Context missing immediately after Init");

    camera.resize(getSceneRect());
    camera.setViewport(getSceneRect(), window.getSize());

    if (!font.openFromFile("assets/Insight Sans SSi.ttf")) {
        throw std::runtime_error("Font not loaded");
    }

    setupImGuiStyle();
}

Renderer::~Renderer() { ImGui::SFML::Shutdown(); }

bool Renderer::isOpen() { return window.isOpen(); }

Input Renderer::pollEvent(const Tools &tools) {
    Input in;

    while (const std::optional event = window.pollEvent()) {
        ImGui::SFML::ProcessEvent(window, *event);

        if (event->is<sf::Event::Closed>()) {
            window.close();
        }

        if (const auto *keyPressed = event->getIf<sf::Event::KeyPressed>()) {
            switch (keyPressed->code) {
                case sf::Keyboard::Key::D:
                    in.toggleDebug = true;
                    break;

                case sf::Keyboard::Key::R:
                    in.reset = true;
                    break;

                case sf::Keyboard::Key::Space:
                    in.togglePause = true;
                    break;

                case sf::Keyboard::Key::N:
                    in.stepOnce = true;
                    break;

                case sf::Keyboard::Key::G:
                    in.toggleGtid = true;
                    break;

                case sf::Keyboard::Key::Q:
                    in.rotationQ = true;
                    break;

                case sf::Keyboard::Key::E:
                    in.rotationE = true;
                    break;

                case sf::Keyboard::Key::Tab:
                    in.toggleUI = true;
                    break;
            }
        }

        if (const auto *mousePressed =
                event->getIf<sf::Event::MouseButtonPressed>()) {
            if (mousePressed->button == sf::Mouse::Button::Left) {
                if (tools.getMove()) {
                    in.selectQuery = true;
                }
                in.mousePressed = true;
            } else if (mousePressed->button == sf::Mouse::Button::Right) {
                in.selectQuery = true;
            } else if (mousePressed->button == sf::Mouse::Button::Middle) {
                in.middleMousePressed = true;
            }
        }

        if (const auto *mouseReleased =
                event->getIf<sf::Event::MouseButtonReleased>()) {
            if (mouseReleased->button == sf::Mouse::Button::Left) {
                in.mouseReleased = true;
            } else if (mouseReleased->button == sf::Mouse::Button::Middle) {
                in.middleMouseReleased = true;
            }
        }

        if (const auto *scroll =
                event->getIf<sf::Event::MouseWheelScrolled>()) {
            if (scroll->wheel == sf::Mouse::Wheel::Vertical) {
                in.scrollDelta += scroll->delta;
            }
        }
    }

    // updateSceneView();
    in.mouseWorldPos = getMouseWorldPos();

    in.middleMouseDown = sf::Mouse::isButtonPressed(sf::Mouse::Button::Middle);

    return in;
}

void Renderer::beginFrame(sf::Time elapsed) {
    window.clear(sf::Color::Black);

    ImGui::SFML::Update(window, elapsed);

    const auto rect = getSceneRect();
    camera.resize(rect);
    camera.setViewport(rect, window.getSize());

    window.setView(camera.getView());
}

void Renderer::drawCircle(Vec2 pos, float radius, sf::Color color,
                          bool highlighted) {
    sf::CircleShape shape(radius);
    shape.setOrigin(
        {radius, radius});  // Установка позиции отрисовки в центр круга
    shape.setPosition(
        {pos.x, pos.y});  // Позиция круга в глобальных координатах
    shape.setFillColor(color);
    if (highlighted) {
        shape.setOutlineColor(sf::Color(90, 190, 255));
        shape.setOutlineThickness(highlightSize);
    }
    window.draw(shape);
}

void Renderer::drawBox(Vec2 pos, Vec2 halfExterns, sf::Color color, float angle,
                       bool highlighted) {
    sf::RectangleShape box;
    box.setSize({halfExterns.x * 2.f, halfExterns.y * 2.f});
    box.setOrigin({halfExterns.x, halfExterns.y});
    box.setPosition({pos.x, pos.y});
    box.setRotation(sf::radians(angle));
    box.setFillColor(color);
    if (highlighted) {
        box.setOutlineColor(sf::Color::Blue);
        box.setOutlineThickness(highlightSize);
    }
    window.draw(box);
}

void Renderer::endFrame() {
    window.setView(window.getDefaultView());

    ImGui::SFML::Render(window);
    window.display();
}

void Renderer::drawLine(Vec2 from, Vec2 to, sf::Color color) {
    sf::VertexArray line(sf::PrimitiveType::Lines, 2);
    line[0] = sf::Vertex{{from.x, from.y}, color};
    line[1] = sf::Vertex{{to.x, to.y}, color};
    window.draw(line);
}

void Renderer::drawPoint(Vec2 pos, float radius, sf::Color color) {
    sf::CircleShape shape(radius);
    shape.setOrigin({radius, radius});
    shape.setPosition({pos.x, pos.y});
    shape.setFillColor(color);
    window.draw(shape);
}

void Renderer::drawArrow(Vec2 start, Vec2 end, float headLen, sf::Color color) {
    drawLine(start, end, color);

    Vec2 back = (start - end).normalized();
    if (back.lengthSquared() < 1e-6f) return;

    constexpr float COS30 = 0.8660254f;
    constexpr float SIN30 = 0.5f;

    Vec2 head = back * headLen;

    Vec2 left(head.x * COS30 - head.y * SIN30, head.x * SIN30 + head.y * COS30);

    Vec2 right(head.x * COS30 + head.y * SIN30,
               -head.x * SIN30 + head.y * COS30);

    drawLine(end, end + left, color);
    drawLine(end, end + right, color);
}

void Renderer::drawSpring(Vec2 from, Vec2 to, sf::Color color) {
    constexpr int zigzagPoints = 12;
    constexpr float maxHalfWidth = 5.0f;

    drawPoint(from, 3.0f, color);  // Якорь

    Vec2 delta = to - from;
    float length = delta.length();
    if (length < 1e-5f) return;

    Vec2 normal = delta / length;
    Vec2 side = {-normal.y, normal.x};

    // По 10% длины с каждого конца оставляем прямыми.
    Vec2 start = from + delta * 0.1f;
    Vec2 end = to - delta * 0.1f;
    float halfWidth = std::min(maxHalfWidth, length * 0.1f);

    drawLine(from, start, color);

    Vec2 prev = start;
    for (int i = 1; i <= zigzagPoints; ++i) {
        float t = static_cast<float>(i) / (zigzagPoints + 1);
        Vec2 point = start + (end - start) * t;

        // Нечётные вершины сдвигаем в одну сторону, чётные — в другую.
        point += side * (i % 2 == 1 ? halfWidth : -halfWidth);

        drawLine(prev, point, color);
        prev = point;
    }

    drawLine(prev, end, color);
    drawLine(end, to, color);
}

Vec2 Renderer::getMouseWorldPos() {
    auto mousePosPixel = sf::Mouse::getPosition(window);

    auto mousePosCoord =
        window.mapPixelToCoords(mousePosPixel, camera.getView());

    return Vec2(mousePosCoord.x, mousePosCoord.y);
}

void Renderer::drawGrid() {
    const sf::Color gridColor(40, 45, 54);

    sf::Vector2f size = camera.getView().getSize();
    sf::Vector2f center = camera.getView().getCenter();

    float left = center.x - size.x / 2.0f;
    float right = center.x + size.x / 2.0f;
    float top = center.y - size.y / 2.0f;
    float bottom = center.y + size.y / 2.0f;

    float startX = std::floor(left / cellSize) * cellSize;
    float startY = std::floor(top / cellSize) * cellSize;

    // Вертикальные линии
    for (float x = startX; x <= right; x += cellSize) {
        drawLine({x, top}, {x, bottom}, gridColor);
    }

    // Горизонтальные линии
    for (float y = startY; y <= bottom; y += cellSize) {
        drawLine({left, y}, {right, y}, gridColor);
    }
}

bool Renderer::drawBodyInspector(Body *body) {
    const ImVec2 windowSize = ImGui::GetIO().DisplaySize;

    ImGui::SetNextWindowPos(ImVec2(windowSize.x - INSPECTOR_WIDTH, 0.0f));

    ImGui::SetNextWindowSize(ImVec2(INSPECTOR_WIDTH, windowSize.y));

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoCollapse;

    bool deleteRequested = false;

    if (ImGui::Begin("Body inspector", nullptr, flags)) {
        if (body == nullptr) {
            ImGui::TextWrapped(
                "Select body (right mouse button).\nOn pause: drag with LMB; "
                "Q/E to rotate.");
        } else {
            if (ImGui::CollapsingHeader("Transform",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::PushItemWidth(130.0f);
                ImGui::InputFloat("Position X", &body->position.x);
                ImGui::InputFloat("Position Y", &body->position.y);

                float aorInDegrees = std::fmod(
                    body->angleOfRotation * 180.f / std::numbers::pi_v<float>,
                    360.f);

                if (aorInDegrees < 0) {
                    aorInDegrees += 360;
                }

                ImGui::InputFloat("Rotation (deg)", &aorInDegrees);
                body->angleOfRotation = (aorInDegrees * std::numbers::pi) / 180;
                ImGui::PopItemWidth();
            }

            if (ImGui::CollapsingHeader("Physics",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::InputFloat("Mass", &body->mass, 1.0f, 5.0f, "%.2f");
                body->mass = std::max(0.0f, body->mass);
                body->updateMass();

                ImGui::InputFloat("Friction", &body->friction, 0.01f, 0.1f,
                                  "%.2f");
                body->friction = std::clamp(body->friction, 0.0f, 1.0f);

                ImGui::InputFloat("Restitution", &body->restitution, 0.01f,
                                  0.1f, "%.2f");
                body->restitution = std::clamp(body->restitution, 0.0f, 1.0f);
            }

            if (ImGui::CollapsingHeader("Appearance",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                if (ImGui::ColorEdit3("Body color", newColor)) {
                    body->setColor(newColor);
                }
            }

            if (ImGui::CollapsingHeader("Statistics",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Text("Position (%.2f, %.2f)", body->position.x,
                            body->position.y);
                ImGui::Text("Velocity %.2f, %.2f", body->velocity.x,
                            body->velocity.y);
                ImGui::Text("Speed %.2f", body->velocity.length());
                ImGui::Text("Angular velocity %.2f (rad/s)",
                            body->angularVelocity);
                ImGui::Text("Angle %.2f rad", body->angleOfRotation);
                ImGui::Text("Mass %.2f kg", body->mass);
                ImGui::Text("Moment of inertia %.1f", body->momentOfInertia);

                ImGui::Separator();

                ImGui::Text("Energy");
                float te = body->mass * body->velocity.length() *
                           body->velocity.length() * 0.5f;
                ImGui::Text("Translational kinetic %.2f", te);
                float re = body->momentOfInertia * body->angularVelocity *
                           body->angularVelocity * 0.5f;
                ImGui::Text("Rotational kinetic %.2f", re);
                ImGui::Text("Total %.2f", te + re);

                ImGui::Separator();

                ImGui::Text("Momentum");
                Vec2 lm = body->velocity * body->mass;
                ImGui::Text("Linear momentum (%.2f, .2f)", lm.x, lm.y);
                ImGui::Text("Spin angular momentum %.2f", body->angularVelocity * body->momentOfInertia);

                if (ImGui::Button("Delete body")) {
                    deleteRequested = true;
                }
            }
        }
    }

    ImGui::End();

    return deleteRequested;
}

void Renderer::drawImGuiPanel(bool &pause, bool &debugDraw, World &world,
                              bool &grid, float fixedDt, bool &record, double simTime, int recordedSteps,Tools &tools) {
    const ImVec2 windowSize = ImGui::GetIO().DisplaySize;

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(PANEL_WIDTH, windowSize.y),
                             ImGuiCond_Always);

    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;

    if (ImGui::Begin("Simulation", nullptr, flags)) {
        ImGui::Text("Scene settings");

        if (ImGui::Button(pause ? "Continue" : "Pause")) {
            pause = !pause;
        }

        if (pause) {
            ImGui::SameLine();
            if (ImGui::Button("Step")) {
                world.step(fixedDt);
            }
        }

        if (ImGui::Button("Reset camera")) {
            camera.reset();
        }

        ImGui::Text("Statistics recording");
        ImGui::Separator();

        ImGui::Text("Status: %s", record ? "Recording" : "No record");
        ImGui::Text("Simulation time: %.3f", simTime);
        ImGui::Text("Recodred steps: %d", recordedSteps);

        ImGui::BeginDisabled(record);
        if (ImGui::Button("Start")) {
            record = true;
        }
        ImGui::EndDisabled();

        ImGui::BeginDisabled(!record);
        if (ImGui::Button("Stop")) {
            record = false;
        }
        ImGui::EndDisabled();

        ImGui::Separator();

        ImGui::Checkbox("Debug draw", &debugDraw);
        ImGui::Checkbox("Grid", &grid);

        ImGui::InputFloat("Gravity Y", &world.gravity.y, 10.0f, 100.0f, "%.0f");
        world.gravity.y = std::clamp(world.gravity.y, -2000.0f, 2000.0f);
        ImGui::InputFloat("Gravity X", &world.gravity.x, 10.0f, 100.0f, "%.0f");
        world.gravity.x = std::clamp(world.gravity.x, -2000.0f, 2000.0f);

        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float widthShape =
            (ImGui::GetContentRegionAvail().x - gap) * 0.5f;
        const float widthTools =
            (ImGui::GetContentRegionAvail().x - 2 * gap) / 3.0f;
        const ImVec2 tileSizeShape{widthShape, 34.0f};
        const ImVec2 tileSizeTools{widthTools, 34.0f};

        ImGui::Separator();

        if (ImGui::CollapsingHeader("Tools", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Button("Create", tileSizeTools)) {
                tools.pick(CREATE);
            }

            ImGui::SameLine();

            if (ImGui::Button("Move", tileSizeTools)) {
                tools.pick(MOVE);
            }

            ImGui::SameLine();

            if (ImGui::Button("Spring", tileSizeTools)) {
                tools.pick(SPRING);
            }

            if (tools.getCreate()) {
                if (ImGui::Button("Circle", tileSizeShape)) {
                    selected = true;
                    tools.pick(CREATE);
                    shapeId = 0;
                }

                ImGui::SameLine();

                if (ImGui::Button("Box", tileSizeShape)) {
                    selected = true;
                    tools.pick(CREATE);
                    shapeId = 1;
                }
            }

            if (tools.getSpring()) {
                ImGui::InputFloat("Stiffness (N/m)", &springForCreate.stiffness,
                                  1.0f, 10.0f, "%.0f");
            }
        }

        if (selected && tools.getCreate()) {
            if (ImGui::CollapsingHeader("Physics",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::InputFloat("Mass", &bodyForCreate.mass, 1.0f, 5.0f,
                                  "%.2f");
                bodyForCreate.mass = std::max(0.0f, bodyForCreate.mass);
                ImGui::InputFloat("Restitution", &bodyForCreate.restitution,
                                  0.01f, 0.1f, "%.2f");
                bodyForCreate.restitution =
                    std::clamp(bodyForCreate.restitution, 0.0f, 1.0f);

                ImGui::InputFloat("Friction", &bodyForCreate.friction, 0.01f,
                                  0.1f, "%.2f");
                bodyForCreate.friction =
                    std::clamp(bodyForCreate.friction, 0.0f, 1.0f);
            }

            if (ImGui::CollapsingHeader("Appearance",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::ColorEdit3("Body color", bodyForCreate.color);
            }

            if (ImGui::CollapsingHeader("Size",
                                        ImGuiTreeNodeFlags_DefaultOpen)) {
                if (shapeId == 0) {
                    ImGui::InputFloat("Radius", &bodyForCreate.radius, 1.0f,
                                      5.0f, "%.1f");
                    bodyForCreate.radius = std::max(1.0f, bodyForCreate.radius);

                    bodyForCreate.shape = CircleShape(bodyForCreate.radius);
                } else if (shapeId == 1) {
                    ImGui::InputFloat("Height", &bodyForCreate.height, 1.0f,
                                      5.0f, "%.1f");
                    bodyForCreate.height = std::max(1.0f, bodyForCreate.height);

                    ImGui::InputFloat("Width", &bodyForCreate.width, 1.0f, 5.0f,
                                      "%.1f");
                    bodyForCreate.width = std::max(1.0f, bodyForCreate.width);

                    bodyForCreate.shape =
                        BoxShape({bodyForCreate.width / 2.0f,
                                  bodyForCreate.height / 2.0f});
                }
            }

            ImGui::Separator();
        }

        if (ImGui::CollapsingHeader("Scene manager",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::InputText("##save_load scene", sceneNameSave, 100);
            std::string path = "saves/";
            path += sceneNameSave;
            path += ".json";

            if (ImGui::Button("Save")) {
                try {
                    world.save(path);
                    errorMessage.clear();
                } catch (const std::exception &error) {
                    errorMessage =
                        std::string("Saving failed: ") + error.what();
                }
            }

            ImGui::SameLine();

            if (ImGui::Button("Load")) {
                try {
                    world.load(path);
                    errorMessage.clear();
                } catch (const std::exception &error) {
                    errorMessage = std::string("Load failed: ") + error.what();
                }
            }
            ImGui::Separator();
        }

        if (!errorMessage.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text,
                                  ImVec4(1.0f, 0.2f, 0.2f, 1.0f));
            ImGui::TextWrapped("%s", errorMessage.c_str());
            ImGui::PopStyleColor();
        }
    }

    ImGui::End();
}

void Renderer::drawStatPanel(float fps, int bodiesCount, int contactsCount,
                             float K) {
    const ImVec2 windowSize = ImGui::GetIO().DisplaySize;

    ImGui::SetNextWindowPos(
        ImVec2(PANEL_WIDTH, windowSize.y - STAT_PANEL_HEIGHT),
        ImGuiCond_Always);
    ImGui::SetNextWindowSize(
        ImVec2(windowSize.x - PANEL_WIDTH - INSPECTOR_WIDTH, STAT_PANEL_HEIGHT),
        ImGuiCond_Always);

    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;

    if (ImGui::Begin("Statistics", nullptr, flags)) {
        ImGui::Text("FPS: %.1f \t|\t", fps);
        ImGui::SameLine();
        ImGui::Text("Bodies: %d \t|\t", bodiesCount);
        ImGui::SameLine();
        ImGui::Text("Contacts: %d \t|\t", contactsCount);
        ImGui::SameLine();
        ImGui::Text("Kinetic energy: %.2f kJ \t|\t", K * 0.001f);
    }

    ImGui::End();
}

sf::FloatRect Renderer::getSceneRect() const {
    const auto size = window.getSize();
    const float w = static_cast<float>(size.x);
    const float h = static_cast<float>(size.y);

    const float left = showUI ? PANEL_WIDTH : 0.0f;
    const float right = showUI ? INSPECTOR_WIDTH : 0.0f;
    const float bottom = showUI ? STAT_PANEL_HEIGHT : 0.0f;

    return {{left, 0.0f},
            {std::max(0.0f, w - left - right), std::max(0.0f, h - bottom)}};
}

// void Renderer::updateSceneView() {
//     const auto window_size = window.getSize();
//
//     const float width = static_cast<float>(window_size.x);
//     const float height = static_cast<float>(window_size.y);
//
//     const auto rect = getSceneRect();
//
//     if (rect.size.x <= 0.0f || rect.size.y <= 0.0f) return;
//
//     constexpr float WORLD_WIDTH = 1280.0f;
//     constexpr float WORLD_HEIGHT = 720.0f;
//
//     const float scale =
//         std::min(rect.size.x / WORLD_WIDTH, rect.size.y / WORLD_HEIGHT);
//
//     sceneView.setCenter({WORLD_WIDTH * 0.5f, WORLD_HEIGHT * 0.5f});
//     sceneView.setSize({rect.size.x / scale, rect.size.y / scale});
//     sceneView.setViewport({{rect.position.x / width, rect.position.y /
//     height},
//                            {rect.size.x / width, rect.size.y / height}});
// }

bool Renderer::isMouseInScene() const {
    return getSceneRect().contains(
        sf::Vector2f(sf::Mouse::getPosition(window)));
}

Body Renderer::GetBodyForCreate() const {
    Body body;
    body.shape = bodyForCreate.shape;
    body.setMass(bodyForCreate.mass);
    body.restitution = bodyForCreate.restitution;
    body.friction = bodyForCreate.friction;
    body.setColor(bodyForCreate.color);
    body.angleOfRotation = bodyForCreate.angle;

    return body;
}

Spring Renderer::GetSpringForCreate() const { return springForCreate; }

bool Renderer::IsSelect() const { return selected; }

void Renderer::setupImGuiStyle() {
    ImGui::StyleColorsDark();

    ImGuiStyle &style = ImGui::GetStyle();

    // Скругления
    style.WindowRounding = 5.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 4.0f;

    // Отступы
    style.WindowPadding = ImVec2(10, 10);
    style.FramePadding = ImVec2(8, 5);
    style.ItemSpacing = ImVec2(8, 8);
    style.ItemInnerSpacing = ImVec2(6, 4);

    // Границы
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;

    // Цвета
    ImVec4 *colors = style.Colors;

    colors[ImGuiCol_WindowBg] = ImVec4(0.12f, 0.13f, 0.16f, 1.0f);

    colors[ImGuiCol_FrameBg] = ImVec4(0.19f, 0.21f, 0.25f, 1.0f);

    colors[ImGuiCol_Button] = ImVec4(0.20f, 0.24f, 0.30f, 1.0f);

    colors[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.40f, 0.60f, 1.0f);

    colors[ImGuiCol_ButtonActive] = ImVec4(0.23f, 0.35f, 0.55f, 1.0f);

    colors[ImGuiCol_Border] = ImVec4(0.23f, 0.25f, 0.29f, 1.0f);

    // Шрифт
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
    io.Fonts->AddFontFromFileTTF("assets/Roboto-Regular.ttf", 16.0f);
    ImGui::SFML::UpdateFontTexture();
}

void Renderer::rotE() { bodyForCreate.angle += 0.05; }
void Renderer::rotQ() { bodyForCreate.angle -= 0.05; }

Camera2D &Renderer::getCamera() { return camera; }