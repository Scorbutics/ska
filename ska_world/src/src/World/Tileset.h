#pragma once
#include <memory>
#include "TilesetRenderable.h"
#include "TilesetCorrespondanceMapper.h"
#include "TilesetLoader.h"
#include "TilesetEvent.h"
#include "TilesetBlend.h"

namespace ska {
	struct Tile;
	class Tileset : public MovableNonCopyable {
	public:
		Tileset(unsigned int tileSize, const TilesetLoader& loader, const TilesetEventLoader& loaderEvent);
		Tileset(Tileset&&) = default;

		Tile& getTile(const Point<int>& coordinates);
		const Tile& getTile(const Point<int>& coordinates) const;

		TileAnimation& getAnimation(const Point<int>& coordinates);
		const TileAnimation& getAnimation(const Point<int>& coordinates) const;

		const Texture& getTexture() const;
		const std::string& getName() const;
		unsigned int getWidth() const;
		unsigned int getHeight() const;

		void update();

		~Tileset() override = default;
		unsigned int getTileSize() const;
		const TilesetEvent& getTilesetEvent() const;

		// Its other images (TilesetBlend) ; nullptr : none. Given before the map is loaded
		void setBlend(std::unique_ptr<TilesetBlend> blend) { m_blend = std::move(blend); }
		const TilesetBlend* getBlend() const { return m_blend.get(); }

		void setPropertiesBitMask(std::size_t x, std::size_t y, unsigned int bitmask);

	private:
		std::string m_tilesetName;
		const unsigned int m_tileSize;

		TilesetRenderable m_renderable;
		TilesetEvent m_event;
		Vector2<Tile> m_blocks{};
		std::unique_ptr<TilesetBlend> m_blend;
	};
	using TilesetPtr = std::unique_ptr<Tileset>;
}
