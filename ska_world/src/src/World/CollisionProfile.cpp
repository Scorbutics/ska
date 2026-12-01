#include <cassert>
#include <optional>

#include "Core/Exceptions/IllegalStateException.h"
#include "Core/Exceptions/ExceptionTrigger.h"
#include "CollisionProfile.h"
#include "Base/Values/Strings/StringUtils.h"
#include "Core/Utils/RectangleUtils.h"

void ska::CollisionProfile::calculate() {
	std::tie(m_blocksX, m_blocksY) = safeGetSizes();

	if (m_blocksX != 0 && m_blocksY != 0) {
		m_collisions.resize(m_layers.size());
		m_cells.resize(m_layers.size());
		auto index = 0u;
		for (auto& col : m_collisions) {
			col.resize(m_blocksX, m_blocksY);
			auto& cells = m_cells[index];
			cells.resize(m_blocksX, m_blocksY);
			for (auto x = 0u; x < m_blocksX; x++) {
				for (auto y = 0u; y < m_blocksY; y++) {
					const auto collision = getHighestCollidingBlock(index, x, y);
					// (Nothing at all there, ex : around a room : there is no tile to return, but it blocks)
					auto nothing = true;
					for (auto layer = 0u; layer <= index; layer++) {
						nothing = nothing && m_layers[layer]->getCollision(x, y) == TileCollision::Void;
					}
					col[x][y] = collision == nullptr && !nothing ? TileCollision::No : TileCollision::Yes;
					// The solid cells : the union of the colliding tiles of the layers ; a void tile under nothing : all of it
					auto solid = std::uint16_t{ 0 };
					auto colliding = false;
					for (auto layer = 0u; layer <= index; layer++) {
						auto& l = *m_layers[layer];
						if (l.getCollision(x, y) == TileCollision::Yes) {
							const auto* block = l.getBlock(x, y);
							solid = static_cast<std::uint16_t>(solid | (block != nullptr ? block->mask : Tile::FullMask));
							colliding = true;
						}
					}
					// (A colliding tile may have no solid cell : ex the foliage of a tree, walked behind)
					if (nothing || (collision != nullptr && !colliding)) {
						solid = Tile::FullMask;
					}
					cells[x][y] = solid;
				}
			}
			index++;
		}
	}
}

ska::CollisionProfile::CollisionProfile(const unsigned int blockSize) :
	CollisionProfile(blockSize, std::vector<LayerPtr>{}) {
}

ska::CollisionProfile::CollisionProfile(const unsigned int blockSize, std::vector<LayerPtr> layers) :
	m_blockSize(blockSize) {

	for (auto& l : layers) {
		assert(l != nullptr);
		m_layers.emplace_back(std::move(l));
	}

	calculate();
}

ska::CollisionProfile::CollisionProfile(const unsigned int blockSize, const std::size_t chunksX, const std::size_t chunksY, const std::size_t chunkBlocksX, const std::size_t chunkBlocksY, const std::size_t layers) :
	m_blocksX(chunksX * chunkBlocksX),
	m_blocksY(chunksY * chunkBlocksY),
	m_blockSize(blockSize),
	m_chunks(chunksX * chunksY, nullptr),
	m_chunksX(chunksX),
	m_chunkBlocksX(chunkBlocksX),
	m_chunkBlocksY(chunkBlocksY),
	m_compositeLayers(layers) {
}

void ska::CollisionProfile::setChunk(const std::size_t chunkX, const std::size_t chunkY, const CollisionProfile* chunk) {
	assert(composite() && chunkX < m_chunksX && chunkY * m_chunksX + chunkX < m_chunks.size());
	m_chunks[chunkY * m_chunksX + chunkX] = chunk;
}

const ska::CollisionProfile* ska::CollisionProfile::chunkAt(std::size_t& blockX, std::size_t& blockY) const {
	if (blockX >= m_blocksX || blockY >= m_blocksY) {
		return nullptr;
	}
	const auto* chunk = m_chunks[(blockY / m_chunkBlocksY) * m_chunksX + blockX / m_chunkBlocksX];
	blockX %= m_chunkBlocksX;
	blockY %= m_chunkBlocksY;
	return chunk;
}

bool ska::CollisionProfile::collide(const std::size_t layerMax, const std::size_t blockX, const std::size_t blockY) const {
	return (solidCells(layerMax, blockX, blockY) & StandCells) != 0;
}

std::uint16_t ska::CollisionProfile::solidCells(const std::size_t layerMax, const std::size_t blockX, const std::size_t blockY) const {
	if (composite()) {
		auto x = blockX;
		auto y = blockY;
		const auto* chunk = chunkAt(x, y);
		return chunk == nullptr ? Tile::FullMask : chunk->solidCells(layerMax, x, y);
	}
	if (layerMax >= m_cells.size() || !m_cells[layerMax].has(blockX, blockY)) {
		return Tile::FullMask;
	}
	return m_cells[layerMax][blockX][blockY];
}

bool ska::CollisionProfile::solidAt(const std::size_t layerMax, const int x, const int y) const {
	if (x < 0 || y < 0 || m_blockSize == 0) {
		return true;
	}
	const auto size = static_cast<int>(m_blockSize);
	const auto cells = solidCells(layerMax, static_cast<std::size_t>(x / size), static_cast<std::size_t>(y / size));
	const auto cx = (x % size) * Tile::MaskCells / size;
	const auto cy = (y % size) * Tile::MaskCells / size;
	return ((cells >> (cy * Tile::MaskCells + cx)) & 1u) != 0;
}

const ska::Tile* ska::CollisionProfile::getBlock(const std::size_t layer, const std::size_t blockX, const std::size_t blockY) const {
	if (composite()) {
		auto x = blockX;
		auto y = blockY;
		const auto* chunk = chunkAt(x, y);
		return chunk == nullptr ? nullptr : chunk->getBlock(layer, x, y);
	}
	return 	m_layers[layer]->getBlock(blockX, blockY);
}

bool ska::CollisionProfile::empty() const {
	return layers() == 0;
}

std::size_t ska::CollisionProfile::layers() const {
	return composite() ? m_compositeLayers : m_layers.size();
}

ska::Rectangle ska::CollisionProfile::placeOnNearestPracticableBlock(const std::size_t layerMax, const Rectangle& hitBox, unsigned int radius) const {
	std::vector<Rectangle> blocksPos;
	auto hitBoxBlock = (Point<int>(hitBox) + Point<int>(hitBox.w, hitBox.h) / 2) / m_blockSize;
	auto result = hitBox;

	if (radius == 0) {
		return result;
	}

	const auto maxWidth = getBlocksX();
	const auto maxHeight = getBlocksY();

	auto blockArea = Rectangle{
		static_cast<int>(hitBoxBlock.x - radius) ,
		static_cast<int>(hitBoxBlock.y - radius),
		static_cast<int>((radius << 1) + 1),
		static_cast<int>((radius << 1) + 1)
	};

	if (blockArea.x < 0) {
		blockArea.x = 0;
	}

	if (blockArea.y < 0) {
		blockArea.y = 0;
	}

	if (blockArea.x + 1 > static_cast<int>(maxWidth)) {
		blockArea.x = maxWidth - 1;
	}

	if (blockArea.y + 1 > static_cast<int>(maxHeight)) {
		blockArea.y = maxHeight - 1;
	}

	if (blockArea.x + blockArea.w > static_cast<int>(maxWidth)) {
		blockArea.w = maxWidth - blockArea.x;
	}

	if (blockArea.y + blockArea.h > static_cast<int>(maxHeight)) {
		blockArea.h = maxHeight - blockArea.y;
	}

	for (unsigned int x = 0; x != static_cast<unsigned int>(blockArea.w); x++) {
		for (unsigned int y = 0; y != static_cast<unsigned int>(blockArea.h); y++) {
			const Rectangle rect{ static_cast<int>(x + blockArea.x), static_cast<int>(y + blockArea.y), hitBox.w, hitBox.h };
			blocksPos.push_back(rect);
		}
	}

	std::sort(blocksPos.begin(), blocksPos.end(), [hitBoxBlock](decltype(*blocksPos.begin())& it1, decltype(*blocksPos.begin())& it2) -> bool {
		return RectangleUtils::distanceSquared<int>(it1, hitBoxBlock) < RectangleUtils::distanceSquared<int>(it2, hitBoxBlock);
	});

	for (const auto& r : blocksPos) {
		if (!collide(layerMax, r.x, r.y)) {
			result = r;
			result.x *= m_blockSize;
			result.y *= m_blockSize;
			break;
		}
	}

	return result;

}

ska::Point<int> ska::CollisionProfile::alignOnBlock(const Rectangle& hitbox) const {
	const auto hitBoxBlock = (Point<int>(hitbox) / m_blockSize) * m_blockSize;
	return Point<int>(hitbox) - hitBoxBlock;
}

unsigned int ska::CollisionProfile::getBlockSize() const {
	return m_blockSize;
}

std::size_t ska::CollisionProfile::getBlocksX() const {
	return m_blocksX;
}

std::size_t ska::CollisionProfile::getBlocksY() const {
	return m_blocksY;
}

const ska::Tile* ska::CollisionProfile::getHighestBlockOnPredicate(const std::size_t layerTop, const std::size_t blockX, const std::size_t blockY, const MarchingSquarePredicate& pred) const {
	if (composite()) {
		auto x = blockX;
		auto y = blockY;
		const auto* chunk = chunkAt(x, y);
		return chunk == nullptr ? nullptr : chunk->getHighestBlockOnPredicate(layerTop, x, y, pred);
	}
	const Tile* voidCollidingTile = nullptr;
	if (layerTop >= m_layers.size()) {
		return nullptr;
	}

	for (auto it = m_layers.crbegin() + (m_layers.size() - layerTop) - 1; it != m_layers.crend(); ++it) {
		auto& l = *it->get();

		const auto& block = l.getBlock(blockX, blockY);
		const auto& collision = pred(block);
		switch (collision) {
		case TileCollision::Yes:
			return block;

			//We consider that if the last layer (= bottom) block is a void one and the upper blocks are not colliding, then the void block is a colliding block.
		case TileCollision::Void:
			voidCollidingTile = block;
			break;

		case TileCollision::No:
		default:
			voidCollidingTile = nullptr;
			break;
		}
	}
	return voidCollidingTile;
}

const ska::Tile* ska::CollisionProfile::getHighestCollidingBlock(const std::size_t layerTop, const std::size_t blockX, const std::size_t blockY) const {
	if (composite()) {
		auto x = blockX;
		auto y = blockY;
		const auto* chunk = chunkAt(x, y);
		return chunk == nullptr ? nullptr : chunk->getHighestCollidingBlock(layerTop, x, y);
	}
	const Tile* voidCollidingTile = nullptr;
	if(layerTop >= m_layers.size()) {
		return nullptr;
	}

	for (auto it = m_layers.crbegin() + (m_layers.size() - layerTop) - 1; it != m_layers.crend(); ++it) {
		auto& l = *it->get();

		const auto& collision = l.getCollision(blockX, blockY);
		const auto& block = l.getBlock(blockX, blockY);
		switch (collision) {
		case TileCollision::Yes:
			return block;

		//We consider that if the last layer (= bottom) block is a void one and the upper blocks are not colliding, then the void block is a colliding block.
		case TileCollision::Void:
			voidCollidingTile = block;
			break;

		case TileCollision::No:
		default:
			voidCollidingTile = nullptr;
			break;
		}
	}
	return voidCollidingTile;
}

const ska::Tile* ska::CollisionProfile::getHighestNonCollidingBlock(const std::size_t layerTop, const std::size_t blockX, const std::size_t blockY) const {
	if (composite()) {
		auto x = blockX;
		auto y = blockY;
		const auto* chunk = chunkAt(x, y);
		return chunk == nullptr ? nullptr : chunk->getHighestNonCollidingBlock(layerTop, x, y);
	}
	const Tile* voidCollidingTile = nullptr;
	if (layerTop >= m_layers.size()) {
		return nullptr;
	}

	for (auto it = m_layers.crbegin() + (m_layers.size() - layerTop) - 1; it != m_layers.crend(); ++it) {
		auto& l = *it->get();

        const auto& block = l.getBlock(blockX, blockY);
		switch (block->collision) {
		case TileCollision::No:
			return block;

		case TileCollision::Void:
		case TileCollision::Yes:
		default:
			break;
		}
	}
	return nullptr;
}

std::pair<std::size_t, std::size_t> ska::CollisionProfile::safeGetSizes() const {
	std::optional<unsigned int> width;
	std::optional<unsigned int> height;

	for(const auto& lRef : m_layers) {
		const auto& l = *lRef;
		if (!width.has_value() || !height.has_value()) {
			width = l.getBlocksX();
			height = l.getBlocksY();
		} else if(width != l.getBlocksX() || height != l.getBlocksY()) {
			ExceptionTrigger<IllegalStateException>("Not every layer has same dimensions meaning that this map is invalid (expected " +
				StringUtils::uintToStr(width.value()) + " width and " + StringUtils::uintToStr(height.value()) + " height for every layer).");
		}
	}

	return std::make_pair(width.value_or(0), height.value_or(0));
}
