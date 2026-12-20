#pragma once

#include <vector>
#include <fstream>

#include "Body.h"
#include "Manifold.h"
#include "Spring.h"

struct World {
    std::vector<Body> bodies;
    std::vector<Spring> springs;
    Vec2 gravity;
    std::vector<Manifold> contacts;
    int selectedBodyIndex = -1;

    void addBody(const Body& b);
    void addSpring(const Spring& s);
    void step(float dt);
    void reset();
    void setupScene();
    void resolveContact(Manifold& contact);
    float kineticEnergy() const;
    bool containsPoint(int bodyIdx, Vec2 point) const;
    void removeBody(int index);
    void save(const std::string& path) const;
    void load(const std::string& path);
    void writeCSV(std::ofstream &file, double simTime) const;

   private:
    void stepInternal(float dt);
};