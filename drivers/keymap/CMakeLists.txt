# SPDX-License-Identifier: MIT
if(CONFIG_CORNIX_KEYMAP AND CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE pan_direction.c os_key.c cursor_acceleration.c precision.c aml_gate.c mod_pass.c mb_pass.c)
  target_sources_ifdef(CONFIG_CORNIX_AUTO_OS app PRIVATE auto_os.c)
endif()
