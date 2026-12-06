#pragma once
#include <cstdint>

namespace offsets {
    // global
    inline constexpr uint64_t uworld_key   = 0x9015538;
    inline constexpr uint64_t uworld_state = 0x9015500;
    inline constexpr uint64_t game_instance = 0x1A8;     // world > game_instance
    inline constexpr uint64_t persistent_level = 0x38;   // world > persistent_level

    // player
    inline constexpr uint64_t localplayers_array = 0x40; // world > game_instance > localplayers_array
    inline constexpr uint64_t localplayer = 0x40;        // world > game_instance > localplayers_array[0]
    inline constexpr uint64_t player_controller = 0x38;  // world > game_instance > localplayers_array[0] > playercontroller
    inline constexpr uint64_t apawn = 0x460;             // world > game_instance > localplayers_array[0] > playercontroller > apawn

    // vector
    inline constexpr uint64_t root_component = 0x230;        // world > game_instance > localplayers_array[0] > playercontroller > apawn > root_component
    inline constexpr uint64_t root_position = 0x164;         // world > game_instance > localplayers_array[0] > playercontroller > apawn > root_component > root_position
    inline constexpr uint64_t damage_handler = 0x9F0;        // world > game_instance > localplayers_array[0] > playercontroller > apawn > damage_handler
    inline constexpr uint64_t velocity = 0x118;              // world > game_instance > localplayers_array[0] > playercontroller > apawn > root_component > Velocity (common)

    // controllers
    inline constexpr uint64_t damage_sections = 0x198;      // world > game_instance > localplayers_array[0] > playercontroller > apawn > damage_handler > damage_sections
    inline constexpr uint64_t current_health = 0x1B0;        // world > game_instance > localplayers_array[0] > playercontroller > apawn > damage_handler > current_health
    inline constexpr uint64_t max_life = 0x1B4;              // world > game_instance > localplayers_array[0] > playercontroller > damage_handler > max_life

    // bones
    inline constexpr uint64_t control_rotation = 0x440;     // world > game_instance > localplayers_array[0] > playercontroller > control_rotation
    inline constexpr uint64_t camera_manager = 0x478;        // world > game_instance > localplayers_array[0] > playercontroller > camera_manager
    inline constexpr uint64_t camera_position = 0x1240;      // world > game_instance > localplayers_array[0] > playercontroller > camera_manager > camera_position
    inline constexpr uint64_t camera_rotation = 0x124C;      // world > game_instance > localplayers_array[0] > playercontroller > camera_manager > camera_rotation
    inline constexpr uint64_t camera_fov = 0x1258;           // world > game_instance > localplayers_array[0] > playercontroller > camera_manager > camera_fov

    inline constexpr uint64_t actor_array = 0xA0;           // world > persistent_level > actor_array
    inline constexpr uint64_t actor_count = 0xB8;           // world > persistent_level > actor_count
    inline constexpr uint64_t team_component = 0x628;       // world > persistent_level > actor_array > team_component
    inline constexpr uint64_t team_id = 0xF8;                // world > persistent_level > actor_array > team_id
    inline constexpr uint64_t bone_array = 0x5C8;            // world > persistent_level > actor_array > bone_array
    inline constexpr uint64_t bone_count = 0x5D0;            // world > persistent_level > actor_array > bone_array + 0x8
    inline constexpr uint64_t component_to_world = 0x250;    // world > persistent_level > actor_array > bone_array > component_to_world
    inline constexpr uint64_t mesh = 0x430;                  // world > persistent_level > actor_array > mesh
    inline constexpr uint64_t unique_id = 0x38;              // actor unique id
    inline constexpr uint64_t is_dormant = 0x100;            // dormant flag (common)
    inline constexpr uint64_t is_visible = 0x501;            // approximation for visibility in some builds
}

