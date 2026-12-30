// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Wi-Fi. With no network saved, or when the saved one has been out of reach for a while, the tower
// opens its own network ("FumeTower-Setup") so the settings page can be reached at
// http://192.168.4.1. That network has a password made up at every start and shown only on the
// tower's screen, so only someone standing in front of it can join.
#ifndef NET_H
#define NET_H

#include <stdint.h>

void net_begin();
void net_loop();
bool net_connected();           // joined the user's network
bool net_setup_ap();            // the setup network is up
const char *net_ap_password();
const char *net_ip();           // this device's address on the user's network, "" when not connected

// Joining a network from the touch screen. A search runs in the background; a join is tried for 20 seconds
// and the name and password are written to the settings only once it has worked.
#define NET_FOUND_MAX 6
struct NetFound { char ssid[33]; int8_t rssi; bool secured; };
void net_scan();                // start a search (does nothing while one runs or a join is being tried)
bool net_scanning();
int net_found(const NetFound **list);   // the networks of the last search, strongest first
enum NetJoin { NET_JOIN_IDLE, NET_JOIN_TRYING, NET_JOIN_FAILED, NET_JOIN_OK };
void net_join(const char *ssid, const char *pass);    // pass "" for a network without a password
NetJoin net_join_state();
enum NetWhy { NET_WHY_UNKNOWN, NET_WHY_PASSWORD, NET_WHY_NOT_FOUND };
NetWhy net_join_why();          // after NET_JOIN_FAILED: what the radio reported meanwhile

#endif
