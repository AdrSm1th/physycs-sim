#pragma once

#include "Body.h"
#include "Vec2.h"

struct Body;

class Spring {
   public:
    float stiffness;

    Spring();
    Vec2 getAttachmentPoint() const;
    int getTetheredBody() const;
    float getNatureLength() const;

    void setAttacmentPoint(Vec2 point);
    void setTetheredBody(const Body &body, int id);
    void setTetheredBodyIndex(int index);

   private:
    Vec2 attachmentPoint;
    int tehteredBodyId;
    float natureLength;
};