#include "Physic/__internalConfig/LoggerConfig.h"
#include "MovementSystem.h"
#include "Space.h"
#include "Core/ECS/Basics/Physic/MovementComponent.h"
#include <cmath>

namespace {
	bool Finite(const ska::cp::Body& body) {
		const auto position = body.getPosition();
		return std::isfinite(position.x) && std::isfinite(position.y);
	}
}

ska::cp::MovementSystem::MovementSystem(ska::EntityManager& em, Space& space) :
	System(em),
	m_space(space) {
}

void ska::cp::MovementSystem::adjustVelocity(const ska::EntityId& entityId, ska::cp::Body& body, const ska::ForceComponent& fc) {
	auto bodyVelocity = ska::Point<float>{ fc.x * 10 , fc.y * 10 };
	body.setVelocity(std::move(bodyVelocity));
}

void ska::cp::MovementSystem::refresh(unsigned int ellapsedTime) {
	const auto& entities = getEntities();
	for (const auto& entity : entities) {
		auto& fc = m_componentAccessor.get<ska::ForceComponent>(entity);
		const auto& bc = m_componentAccessor.get<ska::cp::HitboxComponent>(entity);
		auto& pc = m_componentAccessor.get<ska::PositionComponent>(entity);
		auto& mc = m_componentAccessor.get<ska::MovementComponent>(entity);

		auto& controlBody = m_space.getBody(bc.controlBodyIndex);
		auto& body = m_space.getBody(bc.bodyIndex);

		// A position lost by the solver (not a number : ex a constraint between two bodies of infinite mass) : the body
		// goes back to the last position of the entity, still. Else the entity would be at a position of nothing for
		// good, the camera following it (natively the next steps crash). Before anything else asks for it (Chipmunk aborts on it in Debug)
		if (!Finite(body) || !Finite(controlBody)) {
			SLOG(ska::LogLevel::Error) << "Physics : the body of the entity " << entity << " lost its position (not a number), back to " << pc.x << "; " << pc.y;
			const auto back = ska::cp::Vect{ static_cast<float>(pc.x), static_cast<float>(pc.y) };
			body.recover(back);
			if (bc.controlBodyIndex != bc.bodyIndex) {
				controlBody.recover(back);
			}
			mc.vx = mc.vy = 0.F;
			fc.x = fc.y = 0;
			continue;
		}

		//Velocity : control body
		if (bc.controlBodyIndex != bc.bodyIndex) {
			adjustVelocity(entity, controlBody, fc);
		}

		mc.vx = static_cast<float>(controlBody.getVelocity().x) / 50;
		mc.vy = static_cast<float>(controlBody.getVelocity().y) / 50;
		fc.y = fc.x = 0;
		
		//Position : body
		const auto position = body.getPosition();
		const auto& shape = m_space.getShape(bc.shapeIndex);
		const auto& entityDimensions = shape.getDimensions();
		pc.x = static_cast<long>(position.x);
		pc.y = static_cast<long>(position.y);

		//Rotation : body
		const auto rotation = body.getRotation();
		pc.rotationX = static_cast<float>(rotation.x);
		pc.rotationY = static_cast<float>(rotation.y);

		//Update control body to keep it always near the real body
		controlBody.setPosition(position);
	}
}
