/* web_server.c -- gateway A: embedded 3-node dashboard + /api/data + /api/ingest. */
#include "web_server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "app_state.h"

static const char *TAG = "web";
static httpd_handle_t s_server = NULL;

/* Online if the remote node pushed within this window. */
#define NODE_TIMEOUT_MS 15000

/* Generated from main/page.html -- edit the HTML there and regenerate this literal. */
static const char PAGE_HTML[] =
"<!DOCTYPE html>\n"
"<html lang=\"zh-CN\">\n"
"<head>\n"
"<meta charset=\"utf-8\">\n"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
"<title>ESP8266 气象站 · Метеостанция</title>\n"
"<style>\n"
":root{--bg:#f4f4f0;--panel:#fff;--ink:#1b1f24;--muted:#6b7280;--border:#d8dce2}\n"
"*{box-sizing:border-box}\n"
"body{margin:0;padding:24px 16px;background:var(--bg);color:var(--ink);font-family:system-ui,-apple-system,\"Segoe UI\",Roboto,\"Microsoft YaHei\",sans-serif}\n"
".wrap{max-width:860px;margin:0 auto}\n"
"header{display:flex;align-items:center;gap:12px;padding-bottom:14px;border-bottom:1px solid var(--border);margin-bottom:14px}\n"
".avatar{width:54px;height:58px;border-radius:10px;background:#e6e6e6;border:1px solid var(--border);object-fit:contain;flex:0 0 auto;display:block}\n"
"h1{font-size:19px;margin:0;font-weight:650}\n"
".sub{font-size:12px;color:var(--muted);margin-top:3px;line-height:1.55}\n"
"#net{margin-left:auto;font-size:12px;color:#2e7d32;white-space:nowrap}\n"
"#net.off{color:#c62828}\n"
".nodes{display:grid;gap:12px}\n"
".node{background:var(--panel);border:1px solid var(--border);border-radius:10px;padding:12px 14px}\n"
".nhead{display:flex;align-items:baseline;justify-content:space-between;gap:10px;border-bottom:1px solid #eef0f3;padding-bottom:8px;margin-bottom:10px;flex-wrap:wrap}\n"
".ntitle{font-size:15px;font-weight:650}\n"
".ntitle small{font-weight:400;color:var(--muted);font-size:12px;margin-left:6px}\n"
".nstate{font-size:12px;color:#2e7d32;white-space:nowrap}\n"
".nstate.off{color:#c62828}\n"
".stats{display:flex;gap:24px;flex-wrap:wrap}\n"
".k{font-size:12px;color:var(--muted);line-height:1.4}\n"
".v{font-size:24px;font-weight:600;margin-top:3px;font-variant-numeric:tabular-nums;letter-spacing:-.3px}\n"
".v small{font-size:12px;font-weight:400;color:var(--muted);margin-left:3px;letter-spacing:0}\n"
".chart{border:1px solid #eef0f3;border-radius:8px;padding:8px 10px 4px;margin-top:10px}\n"
".grid2{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:10px}\n"
".grid2 .chart{margin-top:0}\n"
".chead{display:flex;justify-content:space-between;font-size:12px;color:var(--muted);margin-bottom:2px;gap:8px}\n"
".chead b{color:var(--ink);font-weight:600;font-variant-numeric:tabular-nums}\n"
"canvas{display:block;width:100%;height:140px}\n"
"footer{margin-top:12px;font-size:12px;color:var(--muted);display:flex;justify-content:space-between;flex-wrap:wrap;gap:6px}\n"
"@media(max-width:640px){.grid2{grid-template-columns:1fr}}\n"
"</style>\n"
"</head>\n"
"<body>\n"
"<div class=\"wrap\">\n"
"  <header>\n"
"    <img class=\"avatar\" src=\"data:image/png;base64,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\" alt=\"site logo\">\n"
"    <div>\n"
"      <h1>ESP8266 气象站 · Метеостанция</h1>\n"
"      <div class=\"sub\">三节点采集 · 3 узла сбора данных · Проект 1.1<br>节点 A 网关+光照 / Узел A шлюз и освещённость · 节点 B DHT11 / Узел B · 节点 C 磁开关 KY-003 / Узел C · Магнитный датчик</div>\n"
"    </div>\n"
"    <div id=\"net\">● 在线 / В сети</div>\n"
"  </header>\n"
"\n"
"  <div class=\"nodes\">\n"
"    <section class=\"node\">\n"
"      <div class=\"nhead\">\n"
"        <div class=\"ntitle\">节点 A · 网关 + 光照 <small>Узел A · Шлюз и освещённость (KY-018)</small></div>\n"
"        <div class=\"nstate\" id=\"na\">● 在线 / В сети</div>\n"
"      </div>\n"
"      <div class=\"stats\">\n"
"        <div><div class=\"k\">光照 ADC / Освещённость (АЦП)</div><div class=\"v\"><span id=\"light_raw\">--</span><small>/1023</small></div></div>\n"
"        <div><div class=\"k\">光照电压 / Напряжение</div><div class=\"v\"><span id=\"light_mv\">--</span><small>mV</small></div></div>\n"
"      </div>\n"
"      <div class=\"chart\"><div class=\"chead\"><span>光照 ADC · Освещённость (0–1023)</span><span>最新 / Сейчас <b id=\"v_l\">--</b></span></div><canvas id=\"c_l\"></canvas></div>\n"
"    </section>\n"
"\n"
"    <section class=\"node\">\n"
"      <div class=\"nhead\">\n"
"        <div class=\"ntitle\">节点 B · 温湿度 <small>Узел B · Температура и влажность (DHT11)</small></div>\n"
"        <div class=\"nstate off\" id=\"nb\">● 离线 / Не в сети</div>\n"
"      </div>\n"
"      <div class=\"stats\">\n"
"        <div><div class=\"k\">温度 / Температура</div><div class=\"v\"><span id=\"t\">--</span><small>°C</small></div></div>\n"
"        <div><div class=\"k\">湿度 / Влажность</div><div class=\"v\"><span id=\"h\">--</span><small>%RH</small></div></div>\n"
"      </div>\n"
"      <div class=\"grid2\">\n"
"        <div class=\"chart\"><div class=\"chead\"><span>温度 (°C) · Температура</span><span>最新 / Сейчас <b id=\"v_t\">--</b></span></div><canvas id=\"c_t\"></canvas></div>\n"
"        <div class=\"chart\"><div class=\"chead\"><span>湿度 (%RH) · Влажность</span><span>最新 / Сейчас <b id=\"v_h\">--</b></span></div><canvas id=\"c_h\"></canvas></div>\n"
"      </div>\n"
"    </section>\n"
"\n"
"    <section class=\"node\">\n"
"      <div class=\"nhead\">\n"
"        <div class=\"ntitle\">节点 C · 磁开关 <small>Узел C · Магнитный датчик (KY-003)</small></div>\n"
"        <div class=\"nstate off\" id=\"nc\">● 离线 / Не в сети</div>\n"
"      </div>\n"
"      <div class=\"stats\">\n"
"        <div><div class=\"k\">磁铁接近 / Магнит рядом</div><div class=\"v\"><span id=\"mag\">--</span></div></div>\n"
"        <div><div class=\"k\">S 输出电平 / Уровень S</div><div class=\"v\"><span id=\"slevel\">--</span></div></div>\n"
"      </div>\n"
"      <div class=\"chart\"><div class=\"chead\"><span>磁开关历史 (1=磁铁靠近) · История (1 = магнит рядом)</span><span>最新 / Сейчас <b id=\"v_c\">--</b></span></div><canvas id=\"c_c\"></canvas></div>\n"
"    </section>\n"
"  </div>\n"
"\n"
"  <footer><span id=\"status\">等待数据… / Ожидание данных…</span><span>每 2 秒刷新 · 曲线保留最近 60 点（约 2 分钟）· 滤波：16 点去极值平均 + 5 点中值<br>Обновление каждые 2 с · последние 60 точек (~2 мин)</span></footer>\n"
"</div>\n"
"\n"
"<script>\n"
"var MAXN = 60;\n"
"var H = {l: [], t: [], h: [], c: []};\n"
"var charts = [\n"
"  {id:'c_l', key:'l', color:'#b26a00', unit:'',    minRange:24, dec:0, valEl:'v_l'},\n"
"  {id:'c_t', key:'t', color:'#c0392b', unit:'°C',  minRange:1,  dec:1, valEl:'v_t'},\n"
"  {id:'c_h', key:'h', color:'#1c7c8c', unit:'%RH', minRange:2,  dec:1, valEl:'v_h'},\n"
"  {id:'c_c', key:'c', color:'#5b5f97', unit:'',    minRange:1,  dec:0, valEl:'v_c'}\n"
"];\n"
"\n"
"function drawChart(cfg){\n"
"  var cv = document.getElementById(cfg.id);\n"
"  if(!cv) return;\n"
"  var dpr = window.devicePixelRatio || 1;\n"
"  var W = cv.clientWidth || 360, Hh = cv.clientHeight || 140;\n"
"  if(cv.width !== Math.round(W*dpr) || cv.height !== Math.round(Hh*dpr)){\n"
"    cv.width = Math.round(W*dpr); cv.height = Math.round(Hh*dpr);\n"
"  }\n"
"  var x = cv.getContext('2d');\n"
"  x.setTransform(dpr,0,0,dpr,0,0);\n"
"  x.clearRect(0,0,W,Hh);\n"
"  var data = H[cfg.key];\n"
"  var pl = 38, pr = 8, pt = 8, pb = 18;\n"
"  var pw = W - pl - pr, ph = Hh - pt - pb;\n"
"  x.font = '11px system-ui,-apple-system,\"Microsoft YaHei\",sans-serif';\n"
"  if(data.length === 0){\n"
"    x.fillStyle = '#9aa3af'; x.textAlign = 'center';\n"
"    x.fillText('暂无数据 / Нет данных', W/2, Hh/2 + 4);\n"
"    return;\n"
"  }\n"
"  var mn = Math.min.apply(null, data), mx = Math.max.apply(null, data);\n"
"  if(mx - mn < cfg.minRange){\n"
"    var mid = (mn + mx)/2;\n"
"    mn = mid - cfg.minRange/2; mx = mid + cfg.minRange/2;\n"
"  }\n"
"  var pad = (mx - mn) * 0.15;\n"
"  mn -= pad; mx += pad;\n"
"\n"
"  x.strokeStyle = '#e9ecf1'; x.lineWidth = 1;\n"
"  for(var g = 0; g <= 3; g++){\n"
"    var gy = pt + ph*g/3;\n"
"    x.beginPath(); x.moveTo(pl, gy); x.lineTo(W - pr, gy); x.stroke();\n"
"    var gv = mx - (mx - mn) * g/3;\n"
"    x.fillStyle = '#8a93a0'; x.textAlign = 'right';\n"
"    x.fillText(gv.toFixed(cfg.dec), pl - 5, gy + 4);\n"
"  }\n"
"  function px(i){ return data.length > 1 ? pl + pw*i/(MAXN - 1) : pl; }\n"
"  function py(v){ return pt + ph*(1 - (v - mn)/(mx - mn)); }\n"
"\n"
"  x.beginPath();\n"
"  x.moveTo(px(0), pt + ph);\n"
"  for(var i = 0; i < data.length; i++) x.lineTo(px(i), py(data[i]));\n"
"  if(data.length === 1) x.lineTo(px(0) + 1, py(data[0]));\n"
"  x.lineTo(px(data.length - 1), pt + ph);\n"
"  x.closePath();\n"
"  x.fillStyle = cfg.color + '14';\n"
"  x.fill();\n"
"\n"
"  x.beginPath();\n"
"  for(var j = 0; j < data.length; j++){\n"
"    if(j === 0) x.moveTo(px(j), py(data[j])); else x.lineTo(px(j), py(data[j]));\n"
"  }\n"
"  x.strokeStyle = cfg.color; x.lineWidth = 2; x.lineJoin = 'round'; x.lineCap = 'round';\n"
"  x.stroke();\n"
"\n"
"  var li = data.length - 1;\n"
"  x.beginPath(); x.arc(px(li), py(data[li]), 3, 0, Math.PI*2);\n"
"  x.fillStyle = '#fff'; x.fill();\n"
"  x.lineWidth = 1.6; x.strokeStyle = cfg.color; x.stroke();\n"
"\n"
"  x.fillStyle = '#9aa3af';\n"
"  x.textAlign = 'left'; x.fillText('2 分钟前 / 2 мин', pl, Hh - 4);\n"
"  x.textAlign = 'right'; x.fillText('现在 / сейчас', W - pr, Hh - 4);\n"
"\n"
"  var el = document.getElementById(cfg.valEl);\n"
"  if(el) el.textContent = data[li].toFixed(cfg.dec) + (cfg.unit ? (' ' + cfg.unit) : '');\n"
"}\n"
"\n"
"function redraw(){ for(var i = 0; i < charts.length; i++) drawChart(charts[i]); }\n"
"window.addEventListener('resize', redraw);\n"
"\n"
"function setNode(id, ok){\n"
"  var el = document.getElementById(id);\n"
"  el.className = ok ? 'nstate' : 'nstate off';\n"
"  el.textContent = ok ? '● 在线 / В сети' : '● 离线 / Не в сети';\n"
"}\n"
"function setNet(ok, text){\n"
"  var n = document.getElementById('net');\n"
"  n.className = ok ? '' : 'off';\n"
"  n.textContent = '● ' + text;\n"
"}\n"
"\n"
"function poll(){\n"
"  fetch('/api/data', {cache:'no-store'})\n"
"    .then(function(r){ if(!r.ok) throw new Error(r.status); return r.json(); })\n"
"    .then(function(d){\n"
"      document.getElementById('light_raw').textContent = d.light_raw;\n"
"      document.getElementById('light_mv').textContent = d.light_mv;\n"
"      H.l.push(d.light_raw);\n"
"      if(H.l.length > MAXN) H.l.shift();\n"
"      setNode('na', true);\n"
"\n"
"      var b = !!d.dht_ok;\n"
"      if(b){\n"
"        document.getElementById('t').textContent = (d.temp_c10/10).toFixed(1);\n"
"        document.getElementById('h').textContent = (d.hum_pct10/10).toFixed(1);\n"
"        H.t.push(d.temp_c10/10); H.h.push(d.hum_pct10/10);\n"
"        if(H.t.length > MAXN) H.t.shift();\n"
"        if(H.h.length > MAXN) H.h.shift();\n"
"      } else {\n"
"        document.getElementById('t').textContent = '--';\n"
"        document.getElementById('h').textContent = '--';\n"
"      }\n"
"      setNode('nb', b);\n"
"\n"
"      var c = !!d.mag_ok;\n"
"      if(c){\n"
"        var near = !!d.mag;\n"
"        document.getElementById('mag').textContent = near ? '是 / Да' : '否 / Нет';\n"
"        document.getElementById('slevel').textContent = near ? '0' : '1';\n"
"        H.c.push(near ? 1 : 0);\n"
"        if(H.c.length > MAXN) H.c.shift();\n"
"      } else {\n"
"        document.getElementById('mag').textContent = '--';\n"
"        document.getElementById('slevel').textContent = '--';\n"
"      }\n"
"      setNode('nc', c);\n"
"\n"
"      setNet(true, '在线 / В сети');\n"
"      document.getElementById('status').textContent =\n"
"        'light_seq ' + d.light_seq + ' · dht_seq ' + d.dht_seq + ' · mag_seq ' + d.mag_seq + ' · ' + new Date().toLocaleTimeString();\n"
"      redraw();\n"
"    })\n"
"    .catch(function(){\n"
"      setNet(false, '离线 / Не в сети');\n"
"      document.getElementById('status').textContent = '连接断开，重试中… / Связь потеряна, повтор…';\n"
"    });\n"
"}\n"
"poll();\n"
"setInterval(poll, 2000);\n"
"</script>\n"
"</body>\n"
"</html>\n"
"\n";

static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, PAGE_HTML, (ssize_t)strlen(PAGE_HTML));
}

static esp_err_t api_data_handler(httpd_req_t *req)
{
    app_state_t st;
    app_state_get(&st);
    TickType_t now = xTaskGetTickCount();

    int dht_age = -1, dht_online = 0;
    if (st.dht_ok) {
        dht_age = (int)((uint32_t)(now - (TickType_t)st.dht_tick) * portTICK_PERIOD_MS);
        dht_online = (dht_age >= 0 && dht_age < NODE_TIMEOUT_MS);
    }
    int mag_age = -1, mag_online = 0;
    if (st.mag_ok) {
        mag_age = (int)((uint32_t)(now - (TickType_t)st.mag_tick) * portTICK_PERIOD_MS);
        mag_online = (mag_age >= 0 && mag_age < NODE_TIMEOUT_MS);
    }

    char json[384];
    int len = snprintf(json, sizeof(json),
        "{\"light_raw\":%u,\"light_mv\":%u,\"light_seq\":%u,"
        "\"dht_ok\":%d,\"temp_c10\":%d,\"hum_pct10\":%d,\"dht_seq\":%u,\"dht_age_ms\":%d,"
        "\"mag_ok\":%d,\"mag\":%d,\"mag_seq\":%u,\"mag_age_ms\":%d}",
        (unsigned)st.light_raw, (unsigned)st.light_mv, (unsigned)st.light_seq,
        dht_online, st.temp_c10, st.hum_pct10, (unsigned)st.dht_seq, dht_age,
        mag_online, st.mag, (unsigned)st.mag_seq, mag_age);
    if (len < 0 || len >= (int)sizeof(json)) {
        return httpd_resp_send_500(req);
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, json, len);
}

static int query_get_int(const char *query, const char *key, int *out)
{
    char v[16];
    if (httpd_query_key_value(query, key, v, sizeof(v)) != ESP_OK) {
        return 0;
    }
    *out = atoi(v);
    return 1;
}

static esp_err_t send_plain(httpd_req_t *req, const char *status, const char *text)
{
    if (status != NULL) {
        httpd_resp_set_status(req, status);
    }
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_send(req, text, (ssize_t)strlen(text));
}

/* Nodes B/C push via:
 *   /api/ingest?node=b&temp_c10=242&hum_pct10=339&seq=12
 *   /api/ingest?node=c&mag=1&seq=12
 */
static esp_err_t ingest_handler(httpd_req_t *req)
{
    char query[192];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) {
        return send_plain(req, "400 Bad Request", "missing query");
    }
    char node[8] = {0};
    if (httpd_query_key_value(query, "node", node, sizeof(node)) != ESP_OK) {
        return send_plain(req, "400 Bad Request", "missing node");
    }
    int seq = 0;
    query_get_int(query, "seq", &seq);

    if (strcmp(node, "b") == 0) {
        int temp = 0, hum = 0;
        if (!query_get_int(query, "temp_c10", &temp) ||
            !query_get_int(query, "hum_pct10", &hum)) {
            return send_plain(req, "400 Bad Request", "missing temp_c10/hum_pct10");
        }
        if (temp < -400 || temp > 800 || hum < 0 || hum > 1000) {
            return send_plain(req, "400 Bad Request", "value out of range");
        }
        app_state_set_dht(temp, hum, (uint32_t)seq);
        ESP_LOGI(TAG, "ingest B: T=%d.%d C H=%d.%d %%RH seq=%d",
                 temp / 10, temp % 10, hum / 10, hum % 10, seq);
        return send_plain(req, NULL, "OK b");
    } else if (strcmp(node, "c") == 0) {
        int mag = 0;
        if (!query_get_int(query, "mag", &mag)) {
            return send_plain(req, "400 Bad Request", "missing mag");
        }
        if (mag < 0 || mag > 1) {
            return send_plain(req, "400 Bad Request", "mag must be 0 or 1");
        }
        app_state_set_mag(mag, (uint32_t)seq);
        ESP_LOGI(TAG, "ingest C: Hall magnet=%d seq=%d", mag, seq);
        return send_plain(req, NULL, "OK c");
    }
    return send_plain(req, "400 Bad Request", "unknown node");
}

esp_err_t web_server_start(void)
{
    if (s_server != NULL) {
        return ESP_OK;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed: %d", err);
        s_server = NULL;
        return err;
    }
    static const httpd_uri_t uri_index = {
        .uri = "/", .method = HTTP_GET, .handler = index_handler, .user_ctx = NULL
    };
    static const httpd_uri_t uri_api = {
        .uri = "/api/data", .method = HTTP_GET, .handler = api_data_handler, .user_ctx = NULL
    };
    static const httpd_uri_t uri_ingest = {
        .uri = "/api/ingest", .method = HTTP_GET, .handler = ingest_handler, .user_ctx = NULL
    };
    httpd_register_uri_handler(s_server, &uri_index);
    httpd_register_uri_handler(s_server, &uri_api);
    httpd_register_uri_handler(s_server, &uri_ingest);
    ESP_LOGI(TAG, "HTTP server started on port %d (/ /api/data /api/ingest)", config.server_port);
    return ESP_OK;
}
