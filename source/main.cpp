#include <grrlib.h>
#include <gccore.h>
#include <fat.h>
#include <wiiuse/wpad.h>
#include <gccore.h>
#include <ogc/lwp_watchdog.h>   // Needed for gettime and ticks_to_millisecs
#include <stdlib.h>
#include <unistd.h>             // Needed for sleep() and chdir()
#include <dirent.h>             // Needed for DIR, opendir(), closedir()
#include <print>
#include <string>

#include "defs.h"

#include "BMfont5_png.h"
#include "cursor_png.h"
#include "newRocker_ttf.h"

#include "map/state.hpp"
#include "map/country.hpp"

#include "maputils.h"
#include "csv.h"

//#include "imagemaniptest.h"


#define CURSOR_HOTSPOT_X 5.0f
#define CURSOR_HOTSPOT_Y 46.0f

vec2 map_pos(-150, -75);
vec2 map_scale(1, 1);

static u8 CalculateFrameRate(void);
std::string read_file(const char *path);

bool can_open_root_fs()
{
	DIR *root = opendir("/");
	if(root)
	{
		closedir(root);
		return true;
	}
	return false;
}

void die(const char *msg)
{
	perror(msg);
	sleep(5);
	fatUnmount(0);
	exit(0);
}

// Error handling
extern "C" void __exception_setreload(int t);

static bool g_grrlib_active = false;
static bool g_fat_mounted = false;

void fatal_error(const std::string& msg);

bool quit = false;
int main() 
{
	u8 FPS = 0;

	ir_t pointer1; // Wii Remote Pointer 1
	static f32 cursor_x = 320.0f;
	static f32 cursor_y = 240.0f;

	// Debugging to Dolphin
	SYS_STDIO_Report(true);

	__exception_setreload(5);

	std::vector<uint16_t> selectedStates;


	/*const guVector triangle[] = {{400,200,0.0f}, {500,400,0.0f}, {300,400,0.0f}};
	const u32 trianglecolor[] = {GRRLIB_GREEN, GRRLIB_RED, GRRLIB_BLUE};*/

	GRRLIB_Init();
	g_grrlib_active = true;

	WPAD_Init();
	WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);
	WPAD_SetVRes(WPAD_CHAN_0, 640 + 64, 480 - 48);

	/*GRRLIB_texImg *tex_BMfont5 = GRRLIB_LoadTexture(BMfont5_png);

	GRRLIB_texImg *tex_pointer = GRRLIB_LoadTexture(cursor_png);

	GRRLIB_ttfFont *font_game = GRRLIB_LoadTTF(newRocker_ttf, newRocker_ttf_size);*/

	GRRLIB_texImg *tex_BMfont5 = nullptr;
    GRRLIB_texImg *tex_pointer = nullptr;
    GRRLIB_ttfFont *font_game = nullptr;
    GRRLIB_texImg *tex_map_raw = nullptr;
    GRRLIB_texImg *tex_map_image = nullptr;

	//GRRLIB_InitTileSet(font_game, 8, 16, 0);
	//GRRLIB_InitTileSet(tex_pointer, 64, 75, 0);

	try
	{

		tex_BMfont5 = GRRLIB_LoadTexture(BMfont5_png);
        tex_pointer = GRRLIB_LoadTexture(cursor_png);
        font_game = GRRLIB_LoadTTF(newRocker_ttf, newRocker_ttf_size);

        if (!tex_pointer) fatal_error("Failed to load cursor_png texture.");
        if (!font_game)   fatal_error("Failed to load newRocker_ttf font.");

		// Init SD card
		if(!fatInitDefault()) fatal_error("Unable to init FAT filesystem, exiting. \n");
		g_fat_mounted = true;

		if(!can_open_root_fs()) fatal_error("Unable to open root filesystem, exiting.\n");
		if(chdir("/")) fatal_error("Could not change to root directory, exiting.\n");

		std::vector<State> states;
        std::vector<Country> countries;
        {
            std::string map_definitions = read_file("sd:/levedica/map.csv");
            std::string country_definitions = read_file("sd:/levedica/countries.csv");
            std::string state_owner_definitions = read_file("sd:/levedica/states.csv");

            if (map_definitions.empty())         fatal_error("Could not read sd:/levedica/map.csv or file is empty.");
            if (state_owner_definitions.empty()) fatal_error("Could not read sd:/levedica/states.csv or file is empty.");
            if (country_definitions.empty())     fatal_error("Could not read sd:/levedica/countries.csv or file is empty.");

            countries = parse_country_csv(country_definitions);
            states = parse_state_csv(map_definitions, state_owner_definitions);
        } 

        if (countries.empty()) fatal_error("No valid countries parsed from sd:/levedica/countries.csv.");
        if (states.empty())    fatal_error("No valid states parsed from sd:/levedica/map.csv.");

        tex_map_raw = GRRLIB_LoadTextureFromFile("sd:/levedica/map.png");
        if (!tex_map_raw) fatal_error("Could not load sd:/levedica/map.png.");

        tex_map_image = prerenderMap(tex_map_raw, GRRLIB_GRAY, GRRLIB_RED, GRRLIB_WHITE, GRRLIB_BLACK, 1, states, countries);
        if (!tex_map_image) fatal_error("prerenderMap() failed (check map.png dimensions: <= 1024 and divisible by 4).");

        State *selected_state = nullptr;

		//printf((states.at(0).getID() + " - Name: " + states.at(0).getName()).c_str());
		//printf("%d - Name: %s, Owner: %s\n", states.at(0).getID(), states.at(0).getName().c_str(), states.at(0).owner_country.c_str());
		

		// Country selection menu
		int selected_country_idx = 0;
		Country player_country;
		bool country_selected = false;

		while (SYS_MainLoop() && !country_selected) 
		{
			WPAD_ScanPads();
			u32 buttonsDown = WPAD_ButtonsDown(0);

			// Handle exiting
			if (buttonsDown & WPAD_BUTTON_HOME) 
			{
				quit = true; break;
			}

			// Navigate list with D-Pad
			if (buttonsDown & WPAD_BUTTON_DOWN) 
			{
				selected_country_idx = (selected_country_idx + 1) % countries.size();
			}
			if (buttonsDown & WPAD_BUTTON_UP) 
			{
				selected_country_idx = (selected_country_idx - 1 + countries.size()) % countries.size();
			}

			// Confirm
			if (buttonsDown & WPAD_BUTTON_A) 
			{
				if (selected_country_idx >= 0 && selected_country_idx < (int)countries.size())
				{
					player_country = countries[selected_country_idx];
					country_selected = true;
				}
			}

			// Render Menu UI
			GRRLIB_FillScreen(GRRLIB_NAVY);
			std::string title_str = std::string(TITLE) + " " + std::string(VERSION_NUM);
			GRRLIB_PrintfTTF(5, 25, font_game, title_str.c_str(), 16, GRRLIB_WHITE);
			GRRLIB_PrintfTTF(150, 40, font_game, "SELECT YOUR COUNTRY", 32, GRRLIB_WHITE);

			constexpr size_t MAX_VISIBLE = 14;
			size_t scroll_offset = 0;
			if (static_cast<size_t>(selected_country_idx) >= MAX_VISIBLE)
			{
				scroll_offset = static_cast<size_t>(selected_country_idx) - MAX_VISIBLE + 1;
			}

			// Display list of countries
			size_t end_idx = std::min(countries.size(), scroll_offset + MAX_VISIBLE);
			for (size_t i = scroll_offset; i < end_idx; i++)
			{
				u32 color = (i == static_cast<size_t>(selected_country_idx)) ? GRRLIB_YELLOW : GRRLIB_WHITE;
				std::string prefix = (i == static_cast<size_t>(selected_country_idx)) ? "> " : "  ";
				std::string country_str = prefix + countries[i].getName(NONALIGNED);

				size_t row = i - scroll_offset;
				GRRLIB_PrintfTTF(200, 100 + (row * 20), font_game, country_str.c_str(), 16, color);
			}

			
			GRRLIB_Render();
		}


		char text_buffer[256];
		while (!quit && SYS_MainLoop())
		{
			WPAD_ScanPads();

			// If [HOME] was pressed on the first Wiimote, break out of the loop
			if (WPAD_ButtonsDown(0) & WPAD_BUTTON_HOME)  break;

			const u32 buttonsDown = WPAD_ButtonsDown(0);
			const u32 buttonsHeld = WPAD_ButtonsHeld(0);

			WPAD_IR(WPAD_CHAN_0, &pointer1);

			GRRLIB_FillScreen(GRRLIB_NAVY);    // Clear the screen
			WPAD_Rumble(WPAD_CHAN_0, 0);

			GRRLIB_DrawImg((int)map_pos.x, (int)map_pos.y, tex_map_image, 0, map_scale.x, map_scale.y, GRRLIB_WHITE);

			std::string title_str = std::string(TITLE) + " " + std::string(VERSION_NUM);
			GRRLIB_PrintfTTF(5, 25, font_game, title_str.c_str(), 16, GRRLIB_WHITE);

			snprintf(text_buffer, sizeof(text_buffer), "Current FPS: %d", FPS);
			GRRLIB_PrintfTTF(500, 27, font_game, text_buffer, 16, GRRLIB_WHITE);

			//GRRLIB_PrintfTTF(5, 100, font_game, GRRLIB_WHITE, 1, "CSV Contents: %s", map_definitions.c_str());

			/*if(buttonsDown & WPAD_BUTTON_HOME) {
				break;
			}
			if(buttonsHeld & WPAD_BUTTON_LEFT) {
				GRRLIB_PrintfTTF(475, 75, font_game, "LEFT", 16, GRRLIB_WHITE);
			}
			if(buttonsHeld & WPAD_BUTTON_RIGHT) {
				GRRLIB_PrintfTTF(525, 75, font_game, "RIGHT", 16, GRRLIB_WHITE);
			}
			if(buttonsHeld & WPAD_BUTTON_UP) {
				GRRLIB_PrintfTTF(500, 50, font_game, "UP", 16, GRRLIB_WHITE);
			}
			if(buttonsHeld & WPAD_BUTTON_DOWN) {
				GRRLIB_PrintfTTF(500, 100, font_game, "DOWN", 16, GRRLIB_WHITE);
			}
			if(buttonsDown & WPAD_BUTTON_MINUS) {
				GRRLIB_PrintfTTF(500, 150, font_game, "MINUS", 16, GRRLIB_WHITE);
			}
			if(buttonsDown & WPAD_BUTTON_PLUS) {
				GRRLIB_PrintfTTF(500, 175, font_game, "PLUS", 16, GRRLIB_WHITE);
			}*/
			if(buttonsHeld & WPAD_BUTTON_1 && buttonsHeld & WPAD_BUTTON_2) {
				WPAD_Rumble(WPAD_CHAN_0, 1); // Rumble on
				GRRLIB_ScrShot("sd:/levedica/grrlib.png");
				WPAD_Rumble(WPAD_CHAN_0, 0); // Rumble off
			}

			if(pointer1.valid)
			{
				cursor_x = pointer1.x - (tex_pointer->w / 2.0f);
				cursor_y = pointer1.y + CURSOR_HOTSPOT_Y - (tex_pointer->h / 2.0f);
				GRRLIB_DrawImg(cursor_x, cursor_y, tex_pointer, 0, 1, 1, GRRLIB_WHITE);

				GRRLIB_Plot(pointer1.x,     pointer1.y,     GRRLIB_YELLOW);
				GRRLIB_Plot(pointer1.x + 1, pointer1.y,     GRRLIB_YELLOW);
				GRRLIB_Plot(pointer1.x,     pointer1.y + 1, GRRLIB_YELLOW);
				GRRLIB_Plot(pointer1.x + 1, pointer1.y + 1, GRRLIB_YELLOW);

			}

			GRRLIB_Rectangle(0, 350, 400, 130, GRRLIB_GRAY, true);
			snprintf(text_buffer, sizeof(text_buffer), "X: %.2f, Y: %.2f", cursor_x, cursor_y);
			GRRLIB_PrintfTTF(5, 380, font_game, text_buffer, 16, GRRLIB_BLACK);

			// Your country
			snprintf(text_buffer, sizeof(text_buffer), "Your country ID: %s, Name: %s", player_country.getId().c_str(), player_country.getName(NONALIGNED).c_str());
			GRRLIB_PrintfTTF(5, 360, font_game, text_buffer, 16, GRRLIB_BLACK);



			/*snprintf(text_buffer, sizeof(text_buffer), "Clicked pixel color: %u", pixel_color);
			GRRLIB_PrintfTTF(5, 420, font_game, text_buffer, 16, GRRLIB_BLACK);*/

			if (selected_state != nullptr)
			{
				snprintf(text_buffer, sizeof(text_buffer), "State ID: %d, Name: %s", selected_state->getID(), selected_state->getName().c_str());
				GRRLIB_PrintfTTF(5, 420, font_game, text_buffer, 16, GRRLIB_BLACK);

				snprintf(text_buffer, sizeof(text_buffer), "Current Owner: %s", selected_state->owner_country.c_str());
				GRRLIB_PrintfTTF(5, 440, font_game, text_buffer, 16, GRRLIB_BLACK);
			}

			if (pointer1.valid && (buttonsHeld & WPAD_BUTTON_A))
			{
				vec2 click_pos = screen_pos_to_map(vec2(pointer1.x, pointer1.y), map_pos, map_scale, tex_map_raw->w, tex_map_raw->h);

				u32 pixel_color;
				uint16_t state_id;
				if (click_pos.x >= 0 && click_pos.y >= 0)
				{
					pixel_color = GRRLIB_GetPixelFromtexImg((int)click_pos.x, (int)click_pos.y, tex_map_raw);

					u8 r = (pixel_color >> 24) & 0xFF;
					u8 g = (pixel_color >> 16) & 0xFF;
					u8 b = (pixel_color >> 8)  & 0xFF;

					state_id = rgb_to_16bit(r, g, b);

					// find the state with the corresponding ID
					selected_state = getStateByID(states, state_id);


					// temp state painting, TODO replace with actual country system lmao
					/*auto state_it = std::find(selectedStates.begin(), selectedStates.end(), state_id);
					if (state_it == selectedStates.end()) 
					{
						selectedStates.push_back(state_id);

						// rerender
						GX_DrawDone();
						GRRLIB_FreeTexture(tex_map_image);
						tex_map_image = prerenderMap(tex_map_raw, GRRLIB_GRAY, GRRLIB_RED, GRRLIB_WHITE, GRRLIB_BLACK, 1, states, countries);
					} */

					/*snprintf(text_buffer, sizeof(text_buffer), "Position on map: X: %.2f, Y: %.2f", click_pos.x, click_pos.y);
					GRRLIB_PrintfTTF(5, 400, font_game, text_buffer, 16, GRRLIB_BLACK);*/
				}
				
			}
			else if (pointer1.valid && (buttonsDown & WPAD_BUTTON_B))
			{
				vec2 click_pos = screen_pos_to_map(vec2(pointer1.x, pointer1.y), map_pos, map_scale, tex_map_raw->w, tex_map_raw->h);

				u32 pixel_color;
				uint16_t state_id;
				if (click_pos.x >= 0 && click_pos.y >= 0)
				{
					pixel_color = GRRLIB_GetPixelFromtexImg((int)click_pos.x, (int)click_pos.y, tex_map_raw);

					u8 r = (pixel_color >> 24) & 0xFF;
					u8 g = (pixel_color >> 16) & 0xFF;
					u8 b = (pixel_color >> 8)  & 0xFF;

					state_id = rgb_to_16bit(r, g, b);

					// find the state with the corresponding ID
					selected_state = getStateByID(states, state_id);

					if(selected_state)
					{
						// Set that state to be owned by the player's country
						selected_state->owner_country = player_country.getId();

						// rerender
						GX_DrawDone();
						GRRLIB_FreeTexture(tex_map_image);
						tex_map_image = prerenderMap(tex_map_raw, GRRLIB_GRAY, GRRLIB_RED, GRRLIB_WHITE, GRRLIB_BLACK, 1, states, countries, selected_state->getID());
						if (!tex_map_image) fatal_error("Failed to re-render map texture.");
					}
				}
				
			}


			GRRLIB_Render();
			FPS = CalculateFrameRate();
		}
	}
	catch (const std::exception& e)
    {
        fatal_error(std::string("Unhandled C++ exception: ") + e.what());
    }
    catch (...)
    {
        fatal_error("Unhandled unknown C++ exception.");
    }

	// Free some textures
	if (tex_BMfont5)   GRRLIB_FreeTexture(tex_BMfont5);
    if (tex_pointer)   GRRLIB_FreeTexture(tex_pointer);
    if (tex_map_image) GRRLIB_FreeTexture(tex_map_image);
    if (tex_map_raw)   GRRLIB_FreeTexture(tex_map_raw);
    if (font_game)     GRRLIB_FreeTTF(font_game);

	if (g_grrlib_active)
    {
        GRRLIB_Exit(); // Be a good boy, clear the memory allocated by GRRLIB
        g_grrlib_active = false;
    }
	if (g_fat_mounted)
    {
        fatUnmount("sd:"); // Also unmount SD card prettyplease
		fatUnmount("usb:"); // USB too just to be super safe :P
        g_fat_mounted = false;
    }

	return 0;
}

/**
 * This function calculates the number of frames we render each second.
 * @return The number of frames per second.
 */
static u8 CalculateFrameRate(void) {
	static u8 frameCount = 0;
	static u32 lastTime;
	static u8 FPS = 0;
	const u32 currentTime = ticks_to_millisecs(gettime());

	frameCount++;
	if(currentTime - lastTime > 1000) {
		lastTime = currentTime;
		FPS = frameCount;
		frameCount = 0;
	}
	return FPS;
}

std::string read_file(const char *path) {
	FILE *file = fopen(path, "rb");
	if (!file) return "";

	fseek(file, 0, SEEK_END);
	long size = ftell(file);
	fseek(file, 0, SEEK_SET);

	if (size <= 0) { fclose(file); return ""; } // Empty file 

	std::string contents(size, '\0');
	fread(&contents[0], 1, size, file);
	fclose(file);

	return contents;
}

// Error handling
// --------------

void fatal_error(const std::string& msg)
{
    // Log to Dolphin / USB Gecko
    printf("\nFATAL ERROR: %s\n", msg.c_str());

    // Release GRRLIB so we can show text console
    if (g_grrlib_active)
    {
        GRRLIB_Exit();
        g_grrlib_active = false;
    }

    // Initialize fallback text console
    VIDEO_Init();
    GXRModeObj *rmode = VIDEO_GetPreferredMode(NULL);
    void *xfb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
    console_init(xfb, 20, 20, rmode->fbWidth, rmode->xfbHeight, rmode->fbWidth * VI_DISPLAY_PIX_SZ);
    VIDEO_Configure(rmode);
    VIDEO_SetNextFramebuffer(xfb);
    VIDEO_SetBlack(FALSE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (rmode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();

    printf("\x1b[2;0H");
	printf("===%s %s===\n", TITLE, VERSION_NUM);
    printf("=== FATAL ERROR ===\n\n");
    printf("%s\n\n", msg.c_str());
    printf("Press HOME (or A) on Wii Remote to exit.\n");

    // Wait for user input
    while (SYS_MainLoop())
    {
        WPAD_ScanPads();
        u32 down = WPAD_ButtonsDown(0);
        if (down & (WPAD_BUTTON_HOME | WPAD_BUTTON_A))
            break;
        VIDEO_WaitVSync();
    }

    if (g_fat_mounted)
    {
        fatUnmount("sd:");
		fatUnmount("usb:"); // USB too just to be super safe :P
        g_fat_mounted = false;
    }

    exit(1);
}