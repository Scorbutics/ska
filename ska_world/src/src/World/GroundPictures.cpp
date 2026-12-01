#include "GroundPictures.h"
#include <sstream>
#include "Core/Draw/DrawableContainer.h"
#include "Core/Draw/Renderer.h"

std::vector<ska::GroundPicture> ska::ReadGroundPictures(std::istream& in) {
	auto result = std::vector<GroundPicture>{};
	for (auto line = std::string{}; std::getline(in, line);) {
		auto fields = std::istringstream{ line };
		auto picture = GroundPicture{};
		if (fields >> picture.block.x >> picture.block.y >> picture.image) {
			result.push_back(std::move(picture));
		}
	}
	return result;
}

ska::GroundPictures::GroundPictures(std::vector<GroundPicture> pictures, const unsigned int blockSize, const int priority, const Point<int> origin) :
	m_blockSize(static_cast<int>(blockSize)),
	m_origin(origin) {
	for (auto& picture : pictures) {
		m_pictures.push_back({ std::move(picture), nullptr });
	}
	setPriority(priority);
}

void ska::GroundPictures::graphicUpdate(const Rectangle& cameraPos, DrawableContainer& drawables) {
	m_camera = cameraPos;
	drawables.add(*this);
}

void ska::GroundPictures::render(Renderer& renderer) const {
	for (const auto& placed : m_pictures) {
		const auto x = m_origin.x + placed.picture.block.x * m_blockSize - m_camera.x;
		const auto y = m_origin.y + placed.picture.block.y * m_blockSize - m_camera.y;
		// (Right of the screen or below it ; its size, known once loaded)
		if (x >= m_camera.w || y >= m_camera.h || (placed.texture != nullptr &&
			(x + static_cast<int>(placed.texture->getWidth()) <= 0 || y + static_cast<int>(placed.texture->getHeight()) <= 0))) {
			continue;
		}
		if (placed.texture == nullptr) {
			placed.texture = std::make_unique<Texture>(placed.picture.image);
		}
		renderer.render(*placed.texture, x, y, nullptr, 0, nullptr);
	}
}
