#pragma once

#include <array>
#include <functional>
#include <utility>

#include <glm/glm.hpp>
#include "../scene/Object.h"

enum class AnimationType {
    Move,
    Rotate,
    Scale,
    Fade,
    Draw
};

enum class VectorProperty {
    Position,
    Rotation,
    Scale
};

class Animation {
public:
    int objectIndex;
    float startTime;
    float duration;
    std::function<float(float)> interpolation;
    std::array<bool, 3> axes = {true, true, true};
    std::array<std::function<float(float)>, 3> axisInterpolations;

    Animation(int objectIndex, float startTime, float duration)
        : objectIndex(objectIndex), startTime(startTime), duration(duration) {}

    virtual ~Animation() = default;

    float applyInterpolation(float progress) const {
        return interpolation ? interpolation(progress) : progress;
    }

    float applyInterpolation(float progress, std::size_t axis) const {
        if (axis < axisInterpolations.size() && axisInterpolations[axis])
            return axisInterpolations[axis](progress);

        return applyInterpolation(progress);
    }

    virtual void execute(Object* object, float progress) = 0;
};

class MoveAnimation : public Animation {
public:
    
    MoveAnimation(int objectIndex, float startTime, float duration, glm::vec3 startPosition, glm::vec3 endPosition)
        : Animation(objectIndex, startTime, duration), startPosition(startPosition), endPosition(endPosition) {}
    
    void execute(Object* object, float progress) override {
        glm::vec3 value = object->transform.position;

        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (axes[axis])
                value[axis] = glm::mix(startPosition[axis], endPosition[axis],
                                       applyInterpolation(progress, axis));
        }

        object->transform.position = value;
    }
    
private:
    glm::vec3 startPosition;
    glm::vec3 endPosition;
};

class RotateAnimation : public Animation {
public:

    RotateAnimation(int objectIndex, float startTime, float duration, glm::vec3 startRotation, glm::vec3 endRotation)
        : Animation(objectIndex, startTime, duration), startRotation(startRotation), endRotation(endRotation) {}

    void execute(Object* object, float progress) override {
        glm::vec3 value = object->transform.rotation;

        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (axes[axis])
                value[axis] = glm::mix(startRotation[axis], endRotation[axis],
                                       applyInterpolation(progress, axis));
        }

        object->transform.rotation = value;
    }

private:
    glm::vec3 startRotation;
    glm::vec3 endRotation;
};

class ScaleAnimation : public Animation {
public:

    ScaleAnimation(int objectIndex, float startTime, float duration, glm::vec3 startScale, glm::vec3 endScale)
        : Animation(objectIndex, startTime, duration), startScale(startScale), endScale(endScale) {}

    void execute(Object* object, float progress) override {
        glm::vec3 value = object->transform.scale;

        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (axes[axis])
                value[axis] = glm::mix(startScale[axis], endScale[axis],
                                       applyInterpolation(progress, axis));
        }

        object->transform.scale = value;
    }

private:
    glm::vec3 startScale;
    glm::vec3 endScale;
};

class FadeAnimation : public Animation {
public:

    FadeAnimation(int objectIndex, float startTime, float duration, float startOpacity, float endOpacity)
        : Animation(objectIndex, startTime, duration), startOpacity(startOpacity), endOpacity(endOpacity) {}

    void execute(Object* object, float progress) override {
        float value = glm::mix(
            startOpacity,
            endOpacity,
            applyInterpolation(progress)
        );
        
        object->colourMask.w = value;
    }

private:
    float startOpacity;
    float endOpacity;
};


class VectorPropertyAnimation : public Animation {
public:
    VectorPropertyAnimation(int objectIndex, float startTime, float duration,
                            VectorProperty property, glm::vec3 startValue, glm::vec3 endValue)
        : Animation(objectIndex, startTime, duration), property(property),
          startValue(startValue), endValue(endValue) {}

    void execute(Object* object, float progress) override {
        glm::vec3 value = property == VectorProperty::Position ? object->transform.position
            : (property == VectorProperty::Rotation ? object->transform.rotation
                                                    : object->transform.scale);

        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (axes[axis])
                value[axis] = glm::mix(startValue[axis], endValue[axis],
                                       applyInterpolation(progress, axis));
        }

        if (property == VectorProperty::Position)
            object->transform.position = value;
        else if (property == VectorProperty::Rotation)
            object->transform.rotation = value;
        else
            object->transform.scale = value;
    }

private:
    VectorProperty property;
    glm::vec3 startValue;
    glm::vec3 endValue;
};

class PropertyAnimation : public Animation {
public:
    PropertyAnimation(int objectIndex, float startTime, float duration, std::function<void(Object*, float)> apply)
        : Animation(objectIndex, startTime, duration), apply(std::move(apply)) {}

    void execute(Object* object, float progress) override {
        if (apply) {
            apply(object, applyInterpolation(progress));
        }
    }

private:
    std::function<void(Object*, float)> apply;
};

class DrawAnimation : public Animation {
public:

    DrawAnimation(int objectIndex, float startTime, float duration)
        : Animation(objectIndex, startTime, duration) {}

    void execute(Object* object, float progress) override {
        object->animateDraw(progress);
    }

private:
    float startOpacity;
    float endOpacity;
};
