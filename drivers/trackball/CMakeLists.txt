# SPDX-License-Identifier: MIT
target_sources(app PRIVATE paw3222.c)
target_sources_ifdef(CONFIG_CRORB_TB app PRIVATE link_latency.c)
