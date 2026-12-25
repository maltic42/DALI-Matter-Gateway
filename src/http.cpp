// DALI-Matter-Gateway
//
// Copyright (C) 2026 Malte Rudolf
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// See the GNU General Public License for more details.

#include <http.h>
#include <Matter.h>
#include <DaliMatterLight.h>
#include <utils.h>
#include <version.h>

// Build and send the gateway's main HTML page.
// @param server The web server used to send the response.
// @param lights The configured Matter lights.
// @param lightCount The number of configured lights.
// @param lightNames The display name for each light.
// @param lightIsGroup Whether each light represents a DALI group.
// @param lightSetIds The DALI set ID for each light.
// @param lightStatusIds The DALI status ID for each light.
// @param webLog The current log text displayed on the page.

void handleRoot(
  WebServer &server,
  DaliMatterLight lights[],
  uint8_t lightCount,
  const char *lightNames[],
  const bool lightIsGroup[],
  const uint8_t lightSetIds[],
  const uint8_t lightStatusIds[],
  String &webLog
) {
  String html = "<html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<title>DALI-Matter-Gateway</title>";
  html += "<style>";
  html += "*{box-sizing:border-box}body{margin:0;background:#f3f5f6;color:#263238;font-family:Arial,sans-serif;line-height:1.45}";
  html += ".page{max-width:1100px;margin:0 auto;padding:32px 20px}header{padding-bottom:18px;margin-bottom:24px}";
  html += "h1{font-size:28px;font-weight:500;margin:0 0 12px}h2{font-size:18px;font-weight:500;margin:0 0 12px}";
  html += ".status{display:inline-block;padding:5px 10px;border-left:4px solid #607d8b;background:#fff;font-size:14px}";
  html += ".status.ok{border-color:#2e7d32;color:#1b5e20}.status.wait{border-color:#ef6c00;color:#bf360c}";
  html += ".memory{margin-top:8px;color:#78909c;font-size:12px}";
  html += ".section{background:#fff;border-top:3px solid #90a4ae;padding:18px 20px;margin-bottom:20px}";
  html += "table{width:100%;border-collapse:collapse}th,td{text-align:left;vertical-align:middle;padding:11px 8px;border-bottom:1px solid #eceff1}th{color:#607d8b;font-size:12px;font-weight:600;text-transform:uppercase}";
  html += ".rgb-swatch{display:inline-block;width:28px;height:20px;border:1px solid #263238;vertical-align:middle}.rgb-swatch.unavailable{background:linear-gradient(135deg,#fff 47%,#111 48%,#111 52%,#fff 53%)}";
  html += ".state{font:inherit;line-height:inherit}.on{color:#2e7d32}.off{color:#c62828}textarea{display:block;width:calc(100% - 16px);margin:0 8px;min-height:260px;resize:vertical;border:1px solid #cfd8dc;background:#263238;color:#eceff1;padding:12px;font:13px monospace;line-height:1.5}";
  html += "button{border:0;background:#455a64;color:#fff;padding:10px 16px;font-size:14px;cursor:pointer}button:hover{background:#263238}.muted{color:#607d8b;font-size:14px}";
  html += ".footer{background:#e1e6e8;border-top:1px solid #b0bec5;color:#546e7a;padding:8px 20px;margin-top:16px;font-size:13px;display:flex;justify-content:space-between;gap:10px;flex-wrap:wrap}.footer strong{color:#37474f;font-weight:600}.footer .memory{margin-top:0;font-size:inherit;color:inherit}";
  html += "@media(max-width:600px){.page{padding:22px 12px}h1{font-size:24px}.section{padding:14px 12px}th,td{padding:9px 4px}th:nth-child(3),td:nth-child(3){display:none}.footer{padding:8px 12px}.footer span{width:100%}}";
  html += "</style></head><body><main class='page'>";
  html += "<header><h1>DALI-Matter-Gateway</h1><div id='commission-status' class='status ";
  html += Matter.isDeviceCommissioned() ? "ok'>Commissioned" : "wait'>Waiting for commissioning";
  html += "</div></header>";
  // Show light controls only after the Matter device has been commissioned.
  if (Matter.isDeviceCommissioned()) {
    html += "<section class='section'><h2>Lights</h2><table><thead><tr><th>Name</th><th>State</th><th>Brightness</th><th>RGB</th><th>Group</th><th>DALI set ID</th><th>DALI status ID</th></tr></thead><tbody id='lights-body'>";
    for (uint8_t i = 0; i < lightCount; ++i) {
      html += "<tr><td>";
      html += lightNames[i];
      html += "</td><td id='light-state-";
      html += String(i);
      html += "' class='state ";
      html += lights[i].isInitialized()
        ? (lights[i].isOn() ? "on'>ON" : "off'>OFF")
        : "off'>N/A";
      html += "</td><td id='light-brightness-";
      html += String(i);
      html += "'>";
      html += lights[i].isInitialized()
        ? String(lights[i].brightness())
        : "N/A";
      html += "</td><td id='light-rgb-";
      html += String(i);
      html += "'>";
      if (MatterColorLight *color = lights[i].color()) {
        // Render the endpoint's current HSV state as an RGB swatch.
        const espRgbColor_t rgb = color->getColorRGB();
        html += "<span class='rgb-swatch' style='background-color:rgb(";
        html += String(rgb.r) + "," + String(rgb.g) + "," + String(rgb.b);
        html += ")' title='RGB(";
        html += String(rgb.r) + ", " + String(rgb.g) + ", " + String(rgb.b);
        html += ")'></span>";
      } else {
        html += "<span class='rgb-swatch unavailable' title='No RGB color'></span>";
      }
      html += "</td><td>";
      html += lightIsGroup[i] ? "Yes" : "No";
      html += "</td><td>";
      html += String(lightSetIds[i]);
      html += "</td><td>";
      html += String(lightStatusIds[i]);
      html += "</td></tr>";
    }
    html += "</tbody></table><p id='light-count' class='muted'>";
    html += String(lightCount);
    html += " light(s) configured</p></section>";
    html += "</p><form method='POST' action='/decommission'><button type='submit'>Decommission</button></form></section>";

  } else {
    html += "<section class='section'><h2>Pairing</h2><p class='muted'>Manual pairing code</p><p>";
    html += String(Matter.getManualPairingCode().c_str());
  }
  html += "<section class='section'><h2>Log</h2><textarea id='log' readonly>";
  html += escapeHtml(webLog);
  html += "</textarea></section><footer class='footer'><span><strong>Version</strong> ";
  html += APP_VERSION;
  html += "</span><span>";
  html += APP_COPYRIGHT;
  html += "</span><span id='memory' class='memory'>SRAM: ";
  html += String(ESP.getFreeHeap() / 1024);
  html += " / ";
  html += String(ESP.getHeapSize() / 1024);
  html += " KB free | PSRAM: ";
  html += String(ESP.getFreePsram() / 1024);
  html += " / ";
  html += String(ESP.getPsramSize() / 1024);
  html += " KB free</span></footer><script>";
  // Poll the status endpoint to refresh the page without a full reload.
  html += "const log=document.getElementById('log');";
  html += "const memory=document.getElementById('memory');";
  html += "const commissionStatus=document.getElementById('commission-status');";
  html += "const initialCommissioned=";
  html += Matter.isDeviceCommissioned() ? "true;" : "false;";
  html += "const updateStatus=async()=>{try{const response=await fetch('/status',{cache:'no-store'});if(!response.ok)return;const data=await response.json();if(data.commissioned!==initialCommissioned){window.location.reload();return;}commissionStatus.textContent=data.commissioned?'Commissioned':'Waiting for commissioning';commissionStatus.className='status '+(data.commissioned?'ok':'wait');memory.textContent=`SRAM: ${data.freeHeap} / ${data.heapSize} KB free | PSRAM: ${data.freePsram} / ${data.psramSize} KB free`;data.lights.forEach((light,index)=>{const state=document.getElementById('light-state-'+index);const brightness=document.getElementById('light-brightness-'+index);const rgb=document.getElementById('light-rgb-'+index);if(state){state.textContent=light.available?(light.on?'ON':'OFF'):'N/A';state.className='state '+(light.available?(light.on?'on':'off'):'');}if(brightness)brightness.textContent=light.available?light.brightness:'N/A';if(rgb){const swatch=rgb.querySelector('.rgb-swatch');if(light.rgb){swatch.className='rgb-swatch';swatch.style.backgroundColor=`rgb(${light.rgb.join(',')})`;swatch.title=`RGB(${light.rgb.join(', ')})`;}else{swatch.className='rgb-swatch unavailable';swatch.style.backgroundColor='';swatch.title='No RGB color';}}});const wasAtBottom=log.scrollTop+log.clientHeight>=log.scrollHeight-2;const oldTop=log.scrollTop;log.value=data.log;if(wasAtBottom)log.scrollTop=log.scrollHeight;else log.scrollTop=oldTop;}catch(error){}};";
  html += "setInterval(updateStatus,2000);updateStatus();";
  html += "</script></main></body></html>";
  server.send(200, "text/html", html);
}

// Build and send the current gateway status as JSON.
// @param server The web server used to send the response.
// @param lights The configured Matter lights.
// @param lightCount The number of configured lights.
// @param lightNames The display name for each light.
// @param lightIsGroup Whether each light represents a DALI group.
// @param lightSetIds The DALI set ID for each light.
// @param lightStatusIds The DALI status ID for each light.
// @param webLog The current log text included in the response.

void handleStatus(
  WebServer &server,
  DaliMatterLight lights[],
  uint8_t lightCount,
  const char *lightNames[],
  const bool lightIsGroup[],
  const uint8_t lightSetIds[],
  const uint8_t lightStatusIds[],
  String &webLog
) {
  String json = "{\"commissioned\":";
  json += Matter.isDeviceCommissioned() ? "true" : "false";
  json += ",\"version\":\"";
  json += APP_VERSION;
  json += "\",\"copyright\":\"";
  json += APP_COPYRIGHT;
  json += "\"";
  json += ",\"freeHeap\":";
  json += String(ESP.getFreeHeap() / 1024);
  json += ",\"heapSize\":";
  json += String(ESP.getHeapSize() / 1024);
  json += ",\"freePsram\":";
  json += String(ESP.getFreePsram() / 1024);
  json += ",\"psramSize\":";
  json += String(ESP.getPsramSize() / 1024);
  json += ",\"lights\":[";
  // Escape names so quotes and control characters remain valid JSON.
  for (uint8_t i = 0; i < lightCount; ++i) {
    if (i > 0) json += ",";
    json += "{\"name\":\"";
    json += escapeJson(lightNames[i]);
    json += "\",\"on\":";
    json += lights[i].isInitialized() && lights[i].isOn() ? "true" : "false";
    json += ",\"brightness\":";
    json += lights[i].isInitialized() ? String(lights[i].brightness()) : "0";
    json += ",\"rgb\":";
    if (MatterColorLight *color = lights[i].color()) {
      // A null RGB value tells the browser to show the non-color marker.
      const espRgbColor_t rgb = color->getColorRGB();
      json += "[" + String(rgb.r) + "," + String(rgb.g) + "," +
        String(rgb.b) + "]";
    } else {
      json += "null";
    }
    json += ",\"available\":";
    json += lights[i].isInitialized() ? "true" : "false";
    json += "}";
  }
  json += "],\"log\":\"";
  json += escapeJson(webLog);
  json += "\"}";
  server.send(200, "application/json", json);
}
