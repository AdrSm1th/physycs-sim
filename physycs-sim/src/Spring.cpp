#include "Spring.h"

#include "Body.h"

Spring::Spring() {
    stiffness = 25.0f;
    natureLength = 0;
}

Vec2 Spring::getAttachmentPoint() const { return attachmentPoint; }

int Spring::getTetheredBody() const { return tehteredBodyId; }

float Spring::getNatureLength() const { return natureLength; }

void Spring::setAttacmentPoint(Vec2 point) { attachmentPoint = point; }

void Spring::setTetheredBody(const Body &body, int id) {
    tehteredBodyId = id;

    natureLength = (body.position - attachmentPoint).length();
}

void Spring::setTetheredBodyIndex(int index) { tehteredBodyId = index; }