#include "TilesetBlend.h"
#include "Core/Draw/Renderer.h"

void ska::TilesetBlend::render(Renderer& renderer, const Point<int> block, const int x, const int y, const Rectangle& clip) const {
	if (block.x < 0 || block.y < 0 || block.x >= blocksX || block.y >= blocksY) {
		return;
	}
	const auto line = static_cast<std::size_t>(blocksX) + 1;
	const auto first = static_cast<std::size_t>(block.y) * line + static_cast<std::size_t>(block.x);
	for (const auto& image : images) {
		const std::uint8_t a[4] = { image.weights[first], image.weights[first + 1], image.weights[first + line + 1], image.weights[first + line] };
		if (a[0] != 0 || a[1] != 0 || a[2] != 0 || a[3] != 0) {
			renderer.renderFaded(image.texture, x, y, clip, a);
		}
	}
}
