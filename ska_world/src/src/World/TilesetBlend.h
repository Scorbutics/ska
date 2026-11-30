#pragma once
#include <cstdint>
#include <vector>
#include "Core/Point.h"
#include "Core/Rectangle.h"
#include "Graphic/Texture.h"

namespace ska {
	class Renderer;

	// Other images of a tileset (the same tiles in other colours), drawn over it, each with its own weight for each block of the map
	// : the tiles go from one to the other smoothly (ex : the border of two seasons)
	struct TilesetBlend {
		struct Image {
			Texture texture;
			// A byte per corner of the blocks, rows of (blocksX + 1) : 0, the image is not seen .. 255, it covers those before it
			std::vector<std::uint8_t> weights;
		};
		std::vector<Image> images;
		int blocksX = 0;
		int blocksY = 0;

		// The tile of a block of the map, its clip in the images, at a place of the screen
		void render(Renderer& renderer, Point<int> block, int x, int y, const Rectangle& clip) const;
	};
}
