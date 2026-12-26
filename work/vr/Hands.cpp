#include "DispatchXR.h"
#include "Hands.h"

#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void checkInput(XrResult result, const char* stage, const char* detail = nullptr) {
    if (XR_FAILED(result)) {
        std::string message(stage);
        if (detail) message += std::string(" ") + detail;
        throw std::runtime_error(message + " (XrResult " + std::to_string(result) + ")");
    }
}
}

void Hands::setup(XrInstance instance, XrSession session) {
    if (set_ != XR_NULL_HANDLE) throw std::logic_error("Hands::setup called twice");
    clear();
    session_ = session;
    try {
        auto path = [instance](const std::string& name) {
            XrPath value = XR_NULL_PATH;
            checkInput(xrStringToPath(instance, name.c_str(), &value), "xrStringToPath", name.c_str());
            return value;
        };
        const std::string users[] = { "/user/hand/left", "/user/hand/right" };
        for (int i = 0; i < 2; ++i) paths_[i] = path(users[i]);

        XrActionSetCreateInfo createSet{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy_s(createSet.actionSetName, "desktop_controls");
        strcpy_s(createSet.localizedActionSetName, "Desktop controls");
        checkInput(xrCreateActionSet(instance, &createSet, &set_), "xrCreateActionSet");

        std::vector<XrActionSuggestedBinding> bindings;
        auto bind = [&](XrAction& action, XrActionType type, const char* name,
                        const char* label, const char* leftPath, const char* rightPath = nullptr) {
            XrActionCreateInfo create{XR_TYPE_ACTION_CREATE_INFO};
            create.actionType = type;
            strcpy_s(create.actionName, name);
            strcpy_s(create.localizedActionName, label);
            create.countSubactionPaths = 2;
            create.subactionPaths = paths_;
            checkInput(xrCreateAction(set_, &create, &action), "xrCreateAction", name);
            bindings.push_back({action, path(users[0] + "/input/" + leftPath)});
            bindings.push_back({action, path(users[1] + "/input/" + (rightPath ? rightPath : leftPath))});
        };
        bind(aim_, XR_ACTION_TYPE_POSE_INPUT, "point", "Point at desktop", "aim/pose");
        bind(trigger_, XR_ACTION_TYPE_FLOAT_INPUT, "trigger", "Trigger", "trigger/value");
        bind(grip_, XR_ACTION_TYPE_FLOAT_INPUT, "grip", "Grip", "squeeze/value");
        bind(stick_, XR_ACTION_TYPE_VECTOR2F_INPUT, "stick", "Thumbstick", "thumbstick");
        bind(stickClick_, XR_ACTION_TYPE_BOOLEAN_INPUT, "stick_click", "Click thumbstick", "thumbstick/click");
        bind(primary_, XR_ACTION_TYPE_BOOLEAN_INPUT, "primary", "Primary button", "x/click", "a/click");
        bind(secondary_, XR_ACTION_TYPE_BOOLEAN_INPUT, "secondary", "Secondary button", "y/click", "b/click");

        XrInteractionProfileSuggestedBinding suggest{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        suggest.interactionProfile = path("/interaction_profiles/oculus/touch_controller");
        suggest.countSuggestedBindings = static_cast<uint32_t>(bindings.size());
        suggest.suggestedBindings = bindings.data();
        checkInput(xrSuggestInteractionProfileBindings(instance, &suggest), "xrSuggestInteractionProfileBindings", "Oculus Touch");

        for (int i = 0; i < 2; ++i) {
            XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            space.action = aim_;
            space.subactionPath = paths_[i];
            space.poseInActionSpace.orientation.w = 1.0f;
            checkInput(xrCreateActionSpace(session_, &space, &spaces_[i]), "xrCreateActionSpace", users[i].c_str());
        }
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attach.countActionSets = 1;
        attach.actionSets = &set_;
        checkInput(xrAttachSessionActionSets(session_, &attach), "xrAttachSessionActionSets");
    } catch (...) {
        destroy();
        throw;
    }
}

Hands::State Hands::sample(int hand, XrSpace base, XrTime predictedTime) const {
    State result{};
    XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
    get.subactionPath = paths_[hand];
    get.action = aim_;
    XrActionStatePose pose{XR_TYPE_ACTION_STATE_POSE};
    checkInput(xrGetActionStatePose(session_, &get, &pose), "xrGetActionStatePose");
    if (pose.isActive) {
        XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};
        checkInput(xrLocateSpace(spaces_[hand], base, predictedTime, &location), "xrLocateSpace", "aim");
        constexpr XrSpaceLocationFlags valid = XR_SPACE_LOCATION_POSITION_VALID_BIT |
                                               XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        if ((location.locationFlags & valid) == valid) {
            result.tracked = true;
            result.aim = location.pose;
        }
    }

    auto analog = [&](XrAction action) {
        get.action = action;
        XrActionStateFloat state{XR_TYPE_ACTION_STATE_FLOAT};
        checkInput(xrGetActionStateFloat(session_, &get, &state), "xrGetActionStateFloat");
        return state.isActive ? state.currentState : 0.0f;
    };
    auto button = [&](XrAction action) {
        get.action = action;
        XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
        checkInput(xrGetActionStateBoolean(session_, &get, &state), "xrGetActionStateBoolean");
        return state.isActive && state.currentState;
    };
    result.trigger = analog(trigger_);
    result.grip = analog(grip_);
    result.primary = button(primary_);
    result.secondary = button(secondary_);
    result.stickClick = button(stickClick_);
    get.action = stick_;
    XrActionStateVector2f stick{XR_TYPE_ACTION_STATE_VECTOR2F};
    checkInput(xrGetActionStateVector2f(session_, &get, &stick), "xrGetActionStateVector2f");
    if (stick.isActive) {
        result.stickX = stick.currentState.x;
        result.stickY = stick.currentState.y;
    }
    return result;
}

void Hands::update(XrSpace base, XrTime predictedTime) {
    clear();
    XrActiveActionSet active{set_, XR_NULL_PATH};
    XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
    sync.countActiveActionSets = 1;
    sync.activeActionSets = &active;
    const auto status = xrSyncActions(session_, &sync);
    if (status == XR_SESSION_NOT_FOCUSED || status == XR_SESSION_LOSS_PENDING) return;
    checkInput(status, "xrSyncActions");
    const State nextLeft = sample(0, base, predictedTime);
    right = sample(1, base, predictedTime);
    left = nextLeft;
}

void Hands::clear() noexcept {
    left = State{};
    right = State{};
}

void Hands::destroy() noexcept {
    clear();
    for (auto& space : spaces_) {
        if (space != XR_NULL_HANDLE) xrDestroySpace(space);
        space = XR_NULL_HANDLE;
    }
    // OpenXR releases all actions owned by a destroyed action set.
    if (set_ != XR_NULL_HANDLE) xrDestroyActionSet(set_);
    set_ = XR_NULL_HANDLE;
    session_ = XR_NULL_HANDLE;
    aim_ = trigger_ = stick_ = grip_ = primary_ = secondary_ = stickClick_ = XR_NULL_HANDLE;
    paths_[0] = paths_[1] = XR_NULL_PATH;
}
