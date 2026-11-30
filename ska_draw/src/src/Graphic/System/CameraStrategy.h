#pragma once
#include <unordered_set>
#include <memory>
#include "Core/Rectangle.h"
#include "Core/ECS/ECSDefines.h"

namespace ska {
	class CameraStrategy {
	public:
		CameraStrategy() = default;
		virtual ~CameraStrategy() = default;
		virtual std::pair<Rectangle, const EntityId*> focus(const std::unordered_set<EntityId>& processed) = 0;
		// The camera stays inside the world
		virtual bool bounded() const { return true; }
	};
	using CameraStrategyPtr = std::unique_ptr<CameraStrategy>;
}
