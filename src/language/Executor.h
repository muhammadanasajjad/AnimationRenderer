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

    Objects& objects;
    Objects baselineObjects;
    std::vector<SceneDeclarationNode*> scenePlaylist;
    int nextSceneIndex = 0;
    int baseObjectCount = 0;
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
    void resetObjects();

    float evaluateInterpolation(InterpolationDeclarationNode* node, float t);
    float evaluateInlineFunction(ExpressionNode* node, const std::string& parameter, float t);
    float evaluateNumber(ExpressionNode* node, Variables* variables = nullptr);
    float evaluateDuration(ExpressionNode* node);
    glm::vec3 evaluateVector(ExpressionNode* node);
    glm::vec4 evaluateColor(ExpressionNode* node, glm::vec4 fallback);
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
