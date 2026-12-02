#pragma once

#include "esp_err.h"
#include "esp_lcd_types.h"

/* Owns simulation, portable rendering and safe panel presentation. Panel
 * initialization/configuration remains in display. One startup per boot. */
esp_err_t building_clock_app_start(esp_lcd_panel_handle_t panel);
