#pragma once

#include <grrlib.h>
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
#include "defs.h"
#include "utils.h"
#include "map/state.hpp"
#include "map/country.hpp"
#include <unordered_map>

uint16_t rgb_to_16bit(uint8_t r, uint8_t g, uint8_t b) 
{
    uint16_t r_bits = (r * 31 + 127) / 255;
    uint16_t g_bits = (g * 63 + 127) / 255;
    uint16_t b_bits = (b * 31 + 127) / 255;
    
    return (r_bits << 11) | (g_bits << 5) | b_bits;
}

vec2 screen_pos_to_map(vec2 screenPos, vec2 mapPos, vec2 mapScale, u32 map_width, u32 map_height)
{
	vec2 mapCoords(-1, -1);

	// translate relative to map origin
	float dX = screenPos.x - mapPos.x;
	float dY = screenPos.y - mapPos.y;

	// undo zooming
	vec2 rawPos;
	rawPos.x = floorf(dX / mapScale.x);
	rawPos.y = floorf(dY / mapScale.y);

	// check against bounds
	if ((rawPos.x >= 0 && static_cast<int>(rawPos.x) < static_cast<int>(map_width)) && (rawPos.y >= 0 && static_cast<int>(rawPos.y) < static_cast<int>(map_height)))
	{
		mapCoords.x = rawPos.x;
		mapCoords.y = rawPos.y;
	}

	return mapCoords;
}

GRRLIB_texImg* prerenderMap(GRRLIB_texImg *source_map, u32 provinceColor, u32 selectedColor, u32 borderColor, u32 coastlineColor, int borderThickness, const std::vector<State>& states, const std::vector<Country>& countries, int selectedStateID = -1)
{
	if(!source_map || !source_map->data)
	{
		printf("Source map is empty!");
		return nullptr;
	}

	u32 width = source_map->w;
	u32 height = source_map->h;

	if (width == 0 || height == 0 || (width % 4) != 0 || (height % 4) != 0 || width > 1024 || height > 1024)
    {
        printf("Invalid map dimensions (%ux%u): must be <= 1024 and divisible by 4!\n", width, height);
        return nullptr;
    }

	GRRLIB_texImg *output_map = GRRLIB_CreateEmptyTexture(width,height);
	if(!output_map || !output_map->data)
	{
		printf("Failed to create new image of size (%ux%u)!\n", width, height);
		if (output_map) GRRLIB_FreeTexture(output_map);
        return nullptr;
	}

	// Precompute state_id -> owner RGBA color
	std::unordered_map<uint16_t, u32> state_colors;
	state_colors.reserve(states.size());
	for (const State& st : states)
	{
		const Country* owner = getCountryByID(countries, st.owner_country);
		if (owner != nullptr)
		{
			auto [it, inserted] = state_colors.try_emplace(static_cast<uint16_t>(st.getID()), owner->getColor());
			if (!inserted)
			{
				printf("WARNING: Duplicate state_id %d in map.csv!\n", st.getID());
			}
		}
	}

	// neighbor offsets
	/*const int offset_x[4] = { 1, -1,  0,  0 };
    const int offset_y[4] = { 0,  0,  1, -1 };*/

	for(u32 y = 0; y < height; y++)
	{
		for(u32 x = 0; x < width; x++)
		{
			u32 current_pixel = GRRLIB_GetPixelFromtexImg(x, y, source_map);

            u8 r = (current_pixel >> 24) & 0xFF;
            u8 g = (current_pixel >> 16) & 0xFF;
            u8 b = (current_pixel >> 8)  & 0xFF;

			// skip background rendering
			if(r == 255 && g == 255 && b == 255)
			{
				GRRLIB_SetPixelTotexImg(x, y, output_map, GRRLIB_EMPTY);
				continue;
			}

			// neighbor check (for borders)
			bool isBorder = false;
			bool isCoastline = false;

			for(int dy = -borderThickness; dy <= borderThickness; dy++)
			{
				for(int dx = -borderThickness; dx <= borderThickness; dx++)
				{

					// Skip checking the pixel against itself
					if(dx == 0 && dy == 0) continue;

					if(dx*dx + dy*dy > borderThickness*borderThickness) continue;

					int neighbor_x = static_cast<int>(x) + dx;
					int neighbor_y = static_cast<int>(y) + dy;

					if(neighbor_x >= 0 && neighbor_x < static_cast<int>(width) && neighbor_y >= 0 && neighbor_y < static_cast<int>(height)) // if neighbor pixel is in bounds
					{
						u32 neighbor_pixel = GRRLIB_GetPixelFromtexImg(neighbor_x, neighbor_y, source_map);

						if(neighbor_pixel != current_pixel)
						{

							// check if the neighbor is a coastline
							u8 neighbor_r = (neighbor_pixel >> 24) & 0xFF;
							u8 neighbor_g = (neighbor_pixel >> 16) & 0xFF;
							u8 neighbor_b = (neighbor_pixel >> 8) & 0xFF;

							if(neighbor_r == 255 && neighbor_g == 255 && neighbor_b == 255)
							{
								isCoastline = true;
							}
							else if(current_pixel > neighbor_pixel)
							{
								isBorder = true;
							}
						}
					}
					else
					{
						// pixels neighbouring the bounds are obviously borders lol
						isBorder = true;
					}
				}
			}

			if(isCoastline)
			{
				GRRLIB_SetPixelTotexImg(x, y, output_map, coastlineColor);
			}
			else if(isBorder)
			{
				// Check if the current state is the selected one
				uint16_t state_id = rgb_to_16bit(r, g, b);
                GRRLIB_SetPixelTotexImg(x, y, output_map, (state_id == selectedStateID) ? selectedColor : borderColor);
			}
			else
			{
				// If the current pixel's corresponding state ID is in the selectedTiles vector, use the selectedColor; otherwise, use the provinceColor
				uint16_t state_id = rgb_to_16bit(r, g, b);
                auto it = state_colors.find(state_id);
                u32 fill = (it != state_colors.end()) ? it->second : provinceColor;
                GRRLIB_SetPixelTotexImg(x, y, output_map, fill);
			}
		}
	}

	GRRLIB_FlushTex(output_map);
	GX_InvalidateTexAll(); 
    return output_map;

}