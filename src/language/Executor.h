#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "../animation/Timeline.h"
#include "../scene/Object.h"
#include "ASTNode.h"

class Executor {
    friend struct CustomInterpolation;
    friend struct InlineFunction;

    using Objects = std::vector<std::unique_ptr<Object>>;

public:
    Executor(Objects& objects);

    void execute(ProgramNode* program);
    void execute(SceneDeclarationNode* scene);
    void update(float deltaTime);
    void seek(float time);
    void reset();

private:
    using InterpolationFunction = std::function<float(float)>;
    using Variables = std::unordered_map<std::string, float>;

    struct SavedObjectState {
        Transform transform;
        glm::vec4 colourMask = glm::vec4(1.0f);
        float sideLength = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
        float depth = 0.0f;
        float radiusX = 0.0f;
        float radiusY = 0.0f;
        float strokeWidth = 0.0f;
        bool fillEnabled = false;
        bool strokeEnabled = false;
        float fromValue = 0.0f;
        float toValue = 0.0f;
        int samples = 128;
        float extent = 5.0f;
        float step = 1.0f;
        float range = 5.0f;
        float tickLength = 0.15f;
        float headLength = 0.35f;
        float headWidth = 0.18f;
        float lineWidth = 0.05f;
        float shaftWidth = 0.08f;
        float shaftRadius = 0.06f;
        float headRadius = 0.16f;
        bool showTicks = true;
        bool dashed = false;
        float dashLength = 0.3f;
        float gapLength = 0.2f;
        glm::vec4 xColour = glm::vec4(1.0f);
        glm::vec4 yColour = glm::vec4(1.0f);
        glm::vec4 zColour = glm::vec4(1.0f);
        glm::vec4 headColour = glm::vec4(1.0f);
        bool hasCustomHeadColour = false;
        glm::vec3 fromVector = glm::vec3(0.0f);
        glm::vec3 toVector = glm::vec3(1.0f, 0.0f, 0.0f);
        std::string plane = "xy";
    };

    Objects& objects;
    std::vector<SavedObjectState> savedStates;
    std::vector<SavedObjectState> baseStates;
    std::vector<SceneDeclarationNode*> scenePlaylist;
    std::size_t nextSceneIndex = 0;
    std::size_t baseObjectCount = 0;
    std::unordered_map<std::string, int> objectIndices;
    std::unordered_map<std::string, InterpolationFunction> interpolations;
    std::unique_ptr<Timeline> timeline;

    float currentTime = 0.0f;
    float pendingEndTime = 0.0f;
    float playbackTime = 0.0f;
    float activeSceneDuration = 0.0f;

    void validateProgram(ProgramNode* program);
    void validateScene(SceneDeclarationNode* scene);
    void validateInterpolationMap(ASTNode* action,
                                  const std::unordered_map<std::string, std::string>& map,
                                  const std::string& actionName,
                                  std::vector<std::string>& interpolationNames);
    void validateExpression(ExpressionNode* node, std::string parameterName,
                            std::vector<std::string>& interpolationNames);

    void executeObjectDeclaration(ObjectDeclarationNode* node);
    void executeFadeAction(FadeActionNode* node);
    void executeRotateAction(RotateActionNode* node);
    void executeMoveAction(MoveActionNode* node);
    void executeScaleAction(ScaleActionNode* node);
    void executeShowAction(ShowActionNode* node);
    void executeEditAction(EditActionNode* node);
    void executeWaitAction(WaitActionNode* node);
    void executeInterpolationDeclaration(InterpolationDeclarationNode* node);
    void startNextScene();
    void restartPlaylist();

    float evaluateInterpolation(InterpolationDeclarationNode* node, float t);
    float evaluateInlineFunction(ExpressionNode* node, const std::string& parameter, float t);
    float evaluateNumber(ExpressionNode* node, Variables* variables = nullptr);
    float evaluateDuration(ExpressionNode* node);
    glm::vec3 evaluateVector(ExpressionNode* node);
    glm::vec4 evaluateColor(ExpressionNode* node, glm::vec4 fallback);
    static SavedObjectState captureObjectState(Object* object);
    static void restoreObjectState(Object* object, SavedObjectState& state);
    float getPropertyNumber(ObjectExpressionNode* properties, std::string key, float fallback);
    glm::vec3 getPropertyVector(ObjectExpressionNode* properties, std::string key, glm::vec3 fallback);
    std::string getPropertyString(ObjectExpressionNode* properties, std::string key, std::string fallback);
    glm::vec4 getPropertyColour(ObjectExpressionNode* properties, std::string key, glm::vec4 fallback);
    std::array<bool, 3> getVectorAxes(ExpressionNode* node);
    std::array<InterpolationFunction, 3> getAxisInterpolations(
        const std::unordered_map<std::string, std::string>& interpolationMap,
        const std::string& prefix,
        InterpolationFunction fallback);
    InterpolationFunction getMappedInterpolation(
        const std::unordered_map<std::string, std::string>& interpolationMap,
        const std::string& key,
        InterpolationFunction fallback);
    InterpolationFunction getInterpolation(std::string name);
    std::unique_ptr<Object> createObject(std::string objectType, ObjectExpressionNode* properties);
    void applyObjectProperties(Object* object, ObjectExpressionNode* properties);

    int getObjectIndex(std::string name);
};
