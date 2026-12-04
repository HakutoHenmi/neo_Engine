// EventSystem.cpp
// メッセージの送信と、購読の解除。
#include "EventSystem.h"

namespace Engine {

void EventSystem::Emit(const std::string& eventName, float value) {
	auto it = floatListeners_.find(eventName);
	if (it != floatListeners_.end()) {
		for (auto& cb : it->second) {
			cb(value);
		}
	}
}

void EventSystem::EmitString(const std::string& eventName, const std::string& value) {
	auto it = stringListeners_.find(eventName);
	if (it != stringListeners_.end()) {
		for (auto& cb : it->second) {
			cb(value);
		}
	}
}

void EventSystem::EmitVoid(const std::string& eventName) {
	auto it = voidListeners_.find(eventName);
	if (it != voidListeners_.end()) {
		for (auto& cb : it->second) {
			cb();
		}
	}
}

void EventSystem::Clear() {
	floatListeners_.clear();
	stringListeners_.clear();
	voidListeners_.clear();
}

void EventSystem::Unsubscribe(const std::string& eventName) {
	floatListeners_.erase(eventName);
	stringListeners_.erase(eventName);
	voidListeners_.erase(eventName);
}

} // namespace Engine
