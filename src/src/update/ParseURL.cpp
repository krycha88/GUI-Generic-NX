// SPDX-FileCopyrightText: krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

/*
  Copyright (C) krycha88

  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  as published by the Free Software Foundation; either version 2
  of the License, or (at your option) any later version.
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/

#include "ParseURL.h"
#include <stdlib.h>

ParseURL::ParseURL(const char* url) {
  parse(url);
}

void ParseURL::parse(const char* urlStr) {
  protocol[0] = host[0] = path[0] = '\0';
  port = 80;

  const char* p = strstr(urlStr, "://");
  if (p) {
    size_t len = p - urlStr;
    if (len >= sizeof(protocol))
      len = sizeof(protocol) - 1;
    strncpy(protocol, urlStr, len);
    protocol[len] = '\0';
    p += 3;
  }
  else {
    p = urlStr;
    strcpy(protocol, "http");
  }
  if (strcmp(protocol, "https") == 0)
    port = 443;

  const char* slash = strchr(p, '/');
  const char* colon = strchr(p, ':');

  if (colon && (!slash || colon < slash)) {
    size_t len = colon - p;
    if (len >= sizeof(host))
      len = sizeof(host) - 1;
    strncpy(host, p, len);
    host[len] = '\0';
    port = atoi(colon + 1);
  }
  else {
    size_t len = (slash ? (size_t)(slash - p) : strlen(p));
    if (len >= sizeof(host))
      len = sizeof(host) - 1;
    strncpy(host, p, len);
    host[len] = '\0';
  }

  if (slash) {
    strncpy(path, slash, sizeof(path) - 1);
    path[sizeof(path) - 1] = '\0';
  }
  else {
    strcpy(path, "/");
  }
}