#include "wolbox/provisioning.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

#include "wolbox/api_server.h"
#include "wolbox/auth.h"
#include "wolbox/telegram_transport.h"
#include "wolbox/worker_transport.h"
#include "wolbox/platform.h"
#include "wolbox/wifi_mgr.h"

#define AP_IP "192.168.4.1"
#define AP_SSID_PREFIX "Wolbox-"
#ifndef CONFIG_WOLBOX_AP_WINDOW_MIN
#define CONFIG_WOLBOX_AP_WINDOW_MIN 10
#endif
#define AP_WINDOW_US \
    ((uint64_t)CONFIG_WOLBOX_AP_WINDOW_MIN * 60ULL * 1000000ULL)
#define PROVISION_TIMEOUT_MS 15000U
#define BODY_MAX 512U
#define PAGE_MAX 16384U
#define STOP_DELAY_MS 8000U

static const char *TAG = "provisioning";

static wolbox_config_service_t *s_config;
static httpd_handle_t s_httpd;
static wolbox_pop_t s_pop;
static volatile bool s_active;
static int s_dns_sock = -1;
static esp_timer_handle_t s_ap_timer;
static char s_ap_ssid[33];

static const char PAGE_FMT[] =
    "<!doctype html><html lang='en'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Wolbox setup</title><style>"
    ":root{color-scheme:light dark;--bg:#f4f6f9;--surface:#fff;--text:#16202a;"
    "--muted:#556475;--border:#dbe2ea;--border-control:#7d8a9a;--accent:#1f6feb;--accent-text:#fff;"
    "--radius:14px;--control-height:44px;font-family:system-ui,-apple-system,Segoe UI,sans-serif}"
    "@media(prefers-color-scheme:dark){:root{--bg:#0d1117;--surface:#151b22;"
    "--text:#e8eef5;--muted:#a3b1bf;--border:#2a3540;--border-control:#637080;--accent:#4c8dff;"
    "--accent-text:#0b1220}}*{box-sizing:border-box}body{margin:0;"
    "min-height:100vh;display:grid;place-items:center;padding:24px;line-height:1.55;"
    "background:var(--bg);color:var(--text)}::selection{background:var(--accent);color:var(--accent-text)}main{width:min(100%%,460px);"
    "background:var(--surface);border:1px solid var(--border);"
    "border-radius:calc(var(--radius) + 4px);padding:clamp(20px,5vw,32px)}header{display:flex;"
    "align-items:flex-start;justify-content:space-between;gap:12px;"
    "margin-bottom:22px}h1{margin:0;font-size:1.55rem;font-weight:600;letter-spacing:-0.015em}p{margin:0;"
    "line-height:1.5}.muted{color:var(--muted);font-size:.9rem}"
    "select,button{font:inherit}select{width:auto;height:var(--control-height);padding:0 10px;"
    "border:1px solid var(--border-control);border-radius:9px;background:var(--bg);"
    "color:var(--text)}.pair-note{margin-top:24px;padding-top:14px;border-top:1px solid var(--border);"
    "font-size:.82rem}.pair-note summary{color:var(--muted);cursor:pointer}"
    ".pair-note code{display:inline-block;margin-top:6px;"
    "font-family:ui-monospace,SFMono-Regular,Menlo,monospace;"
    "font-size:1rem;letter-spacing:.18em;color:var(--accent)}"
    ".pair-note p{margin:6px 0 0}"
    "#scan-out{margin:6px 0 0;font-size:.82rem}#scan-out:empty{display:none}"
    "label{display:flex;flex-direction:column;gap:6px;margin-top:14px;"
    "font-size:.92rem}input{width:100%%;height:var(--control-height);padding:0 12px;"
    "border:1px solid var(--border-control);border-radius:10px;background:var(--bg);"
    "color:inherit;font:inherit}.row{display:grid;"
    "grid-template-columns:1fr auto;gap:8px;align-items:end}"
    "button{height:var(--control-height);padding:0 14px;border:0;border-radius:10px;cursor:pointer;"
    "background:var(--accent);color:var(--accent-text);font-weight:600;transition:background-color 150ms ease,border-color 150ms ease,color 150ms ease}"
    "button:hover:not(:disabled){filter:brightness(.93)}button.secondary:hover:not(:disabled){background:var(--bg);filter:none}"
    "button:active:not(:disabled){transform:translateY(1px)}"
    "button.secondary{background:transparent;color:var(--text);"
    "border:1px solid var(--border-control)}button.wide{width:100%%;margin-top:18px}"
    "#out{min-height:1.4em;margin-top:16px;color:var(--muted);"
    "white-space:pre-wrap}#out:empty{display:none}.key{margin-top:18px;padding:16px;"
    "border:1px solid var(--accent);border-radius:var(--radius);"
    "background:var(--bg)}.key-head{display:flex;align-items:center;"
    "justify-content:space-between;gap:8px;margin-bottom:8px}"
    ".key-actions{display:flex;align-items:center;gap:8px;margin-left:auto}"
    ".key code{display:block;overflow-wrap:anywhere;font-size:.9rem}"
    ".copy{display:inline-flex;align-items:center;justify-content:center;gap:6px;height:32px;min-height:32px;padding:0 10px;border-radius:9px;text-decoration:none;line-height:1;"
    "font-size:.82rem;background:var(--surface);color:var(--text);"
    "border:1px solid var(--border-control)}.copy svg{width:14px;height:14px}.secret{position:relative}.secret input{padding-right:44px}.eye{position:absolute;right:6px;top:50%%;transform:translateY(-50%%);display:inline-flex;align-items:center;justify-content:center;width:32px;height:32px;min-height:32px;padding:0;border:0;border-radius:8px;background:transparent;color:var(--muted)}.eye svg{width:18px;height:18px}"
    "#lang{height:var(--control-height);min-height:var(--control-height);padding:0 10px}"
    "[hidden]{display:none!important}"
    "*:focus-visible{outline:2px solid var(--accent);outline-offset:2px}"
    "@media(max-width:480px){body{padding:12px}main{padding:20px}"
    "header{flex-direction:column}.row{grid-template-columns:1fr}}"
    "</style></head><body><main><header><div><h1>Wolbox</h1>"
    "<p class='muted' data-i18n='subtitle'>Connect the device to your WiFi.</p>"
    "</div><select id='lang' aria-label='Language' data-i18n-aria='language'><option value='en'>English</option>"
    "<option value='es'>Español</option></select></header>"
    "<label><span data-i18n='network'>WiFi network</span>"
    "<div class='row'><select id='ssid_select'><option value='' data-i18n='choose'>"
    "Choose a network</option></select><button id='scan' class='secondary' type='button'"
    " data-i18n='scan'>Scan networks</button></div></label>"
    "<p id='scan-out' class='muted' role='status'></p>"
    "<p class='muted' data-i18n='wifiHelp'>The ESP32 only sees 2.4 GHz networks. "
    "If yours does not appear, type the SSID manually.</p>"
    "<label><span>SSID</span><input id='ssid' maxlength='32' autocomplete='off' aria-label='SSID' data-i18n-aria='ssid'></label>"
    "<label><span data-i18n='password'>Password</span><div class='secret'>"
    "<input id='password' type='password' maxlength='64' aria-label='Password' data-i18n-aria='password'>"
    "<button id='eye' class='eye' type='button' aria-label='Show password' data-i18n-aria='showPassword'>"
    "<svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2'>"
    "<path d='M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7S2 12 2 12Z'/>"
    "<circle cx='12' cy='12' r='3'/></svg></button></div></label>"
    "<label><span data-i18n='apiLabel'>API key (optional)</span>"
    "<input id='api_key' maxlength='64' autocomplete='off' spellcheck='false' aria-label='API key' data-i18n-aria='apiLabel'>"
    "<span class='muted' data-i18n='apiHelp'>64 hex characters for the local dashboard "
    "and API. Leave empty to generate one; it is shown once. Generate one with "
    "openssl rand -hex 32.</span></label>"
    "<button id='go' class='wide' type='button' data-i18n='connect'>Connect</button>"
    "<p id='out' role='status'></p>"
    "<div id='keyCard' class='key' hidden><div class='key-head'><strong"
    " data-i18n='apiKey'>API key</strong><div class='key-actions'>"
    "<button id='copy' class='copy' type='button'>"
    "<svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2'>"
    "<rect x='9' y='9' width='11' height='11' rx='2'/><path d='M5 15V5h10'/></svg>"
    "<span data-i18n='copy'>Copy</span></button>"
    "<a id='download' class='copy' download='wolbox-api-key.txt' hidden>"
    "<svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2'>"
    "<path d='M12 3v12'/><path d='m7 10 5 5 5-5'/><path d='M5 21h14'/></svg>"
    "<span data-i18n='download'>Download</span></a></div></div><code id='apiKey'></code>"
    "<p class='muted' data-i18n='keyOnce'>Copy or download it now. It cannot be recovered. If you lose it, open the configuration AP with three quick resets and set a new one.</p></div>"
    "<details class='pair-note'><summary data-i18n='pairLabel'>Pairing code (PoP)</summary>"
    "<p><code id='pop'>%s</code></p>"
    "<p class='muted' data-i18n='pairHelp'>One-time code shown on this setup page. It authorizes the configuration request.</p></details>"
    "</main><script>const $=(id)=>document.getElementById(id);const passwordBox=$('password');const eye=$('eye');let downloadUrl='';"
    "const I18N={en:{subtitle:'Connect the device to your WiFi.',language:'Language',"
    "pairLabel:'Pairing code (PoP)',pairHelp:'One-time code shown on this setup page. It authorizes the configuration request.',network:'WiFi network',"
    "choose:'Choose a network',ssid:'SSID',scan:'Scan networks',wifiHelp:'The ESP32 only sees "
    "2.4 GHz networks. If yours does not appear, type the SSID manually.',"
    "password:'Password',showPassword:'Show password',hidePassword:'Hide password',apiLabel:'API key (optional)',apiHelp:'64 hex characters "
    "for the local dashboard and API. Leave empty to generate one; it is shown once. "
    "Generate one with openssl rand -hex 32.',connect:'Connect',apiKey:'API key',"
    "copy:'Copy',download:'Download',copied:'Copied',copyFailed:'Select and copy',keyOnce:'Copy or download it now. It cannot be recovered. If you lose it, open the configuration AP with three quick resets and set a new one.',scanning:'Scanning networks…',networks:'{n} "
    "networks found',scanFailed:'Could not scan: ',connecting:'Connecting…',"
    "connected:'Connected. IP: {ip}',next:'The setup AP will close. Connect to your WiFi and open http://{ip}/ to configure Telegram and Worker.',error:'Error: ',networkError:'Network error: ',"
    "keyProvided:'Using the API key you entered.'},"
    "es:{subtitle:'Conecta el equipo a tu WiFi.',language:'Idioma',pairLabel:'Código de emparejamiento "
    "(PoP)',pairHelp:'Código de un solo uso que muestra esta página. Autoriza la petición de configuración.',network:'Red WiFi',"
    "choose:'Elegir red',ssid:'SSID',scan:'Buscar redes',wifiHelp:'El ESP32 solo ve redes de "
    "2,4 GHz. Si no aparece, escribe el SSID a mano.',password:'Contraseña',showPassword:'Mostrar contraseña',hidePassword:'Ocultar contraseña',"
    "apiLabel:'API key (opcional)',apiHelp:'64 caracteres hex para el dashboard local "
    "y la API. Déjalo vacío para generar una; se muestra una sola vez. Genera una con "
    "openssl rand -hex 32.',connect:'Conectar',apiKey:'API key',copy:'Copiar',download:'Descargar',"
    "copied:'Copiado',copyFailed:'Selecciona y copia',keyOnce:'Cópiala o descárgala ahora. No se puede recuperar. Si la pierdes, abre el AP de configuración con tres reinicios rápidos y establece una nueva.',scanning:'Buscando redes…',"
    "networks:'{n} redes encontradas',scanFailed:'No se pudo escanear: ',"
    "connecting:'Conectando…',connected:'Conectado. IP: {ip}',next:'El AP de configuración se cerrará. Conéctate a tu WiFi y abre http://{ip}/ para configurar Telegram y Worker.',error:'Error: ',"
    "networkError:'Error de red: ',keyProvided:'Usando la API key que introdujiste.'}};"
    "let lang=(localStorage.getItem('wolbox.lang')==='es')?'es':'en';"
    "const t=(k)=>I18N[lang][k]||I18N.en[k]||k;const updateEye=()=>{eye.setAttribute('aria-label',t(passwordBox.type==='password'?'showPassword':'hidePassword'));};const setDownload=(key)=>{if(downloadUrl)URL.revokeObjectURL(downloadUrl);const blob=new Blob(['Wolbox API key: '+key],{type:'text/plain'});downloadUrl=URL.createObjectURL(blob);const link=$('download');link.href=downloadUrl;link.download='wolbox-api-key.txt';link.hidden=false;link.onclick=async(event)=>{if(navigator.share&&/Android/i.test(navigator.userAgent)){event.preventDefault();try{await navigator.share({title:'Wolbox API key',text:'Wolbox API key: '+key});return;}catch(err){if(err.name==='AbortError')return;}const tmp=document.createElement('a');tmp.href=downloadUrl;tmp.download='wolbox-api-key.txt';tmp.click();}};};"
    "function apply(){document.documentElement.lang=lang;$('lang').value=lang;"
    "document.querySelectorAll('[data-i18n]').forEach(el=>{el.textContent=t(el.dataset.i18n);});document.querySelectorAll('[data-i18n-aria]').forEach(el=>{el.setAttribute('aria-label',t(el.dataset.i18nAria));});updateEye();}"
    "$('lang').onchange=(e)=>{lang=e.target.value;localStorage.setItem('wolbox.lang',lang);"
    "apply();};const out=$('out');const sel=$('ssid_select');"
    "const scanOut=$('scan-out');"
    "$('scan').onclick=async()=>{scanOut.textContent=t('scanning');"
    "try{const r=await fetch('/api/v1/scan');const j=await r.json();"
    "sel.innerHTML='';const first=document.createElement('option');first.value='';"
    "first.textContent=t('choose');sel.appendChild(first);"
    "(j.networks||[]).forEach(n=>{const o=document.createElement('option');"
    "o.value=n.ssid;o.textContent=(n.ssid||'(hidden)')+' · '+n.rssi+' dBm';"
    "sel.appendChild(o);});scanOut.textContent=t('networks').replace('{n}',"
    "(j.networks?j.networks.length:0));}catch(e){scanOut.textContent=t('scanFailed')+e;}};"
    "sel.onchange=()=>{if(sel.value)$('ssid').value=sel.value;};"
    "$('go').onclick=async()=>{out.textContent=t('connecting');"
    "const body={ssid:$('ssid').value,password:$('password').value,"
    "pop:$('pop').textContent.trim(),api_key:$('api_key').value};"
    "try{const r=await fetch('/api/v1/provision',{method:'POST',"
    "headers:{'content-type':'application/json'},body:JSON.stringify(body)});"
    "const j=await r.json();if(j.ok){out.textContent=t('connected').replace('{ip}',j.ip)+' '+t('next').replace('{ip}',j.ip);"
    "if(j.api_key){$('apiKey').textContent=j.api_key;$('keyCard').hidden=false;setDownload(j.api_key);}"
    "else{out.textContent+=' '+t('keyProvided');}}else{out.textContent=t('error')+"
    "(j.error&&j.error.message?j.error.message:r.status);}}catch(e){"
    "out.textContent=t('networkError')+e;}};"
    "$('copy').onclick=async()=>{const node=$('apiKey');const text=node.textContent.trim();"
    "if(!text)return;const label=$('copy').querySelector('span');"
    "try{if(navigator.clipboard&&window.isSecureContext){await navigator.clipboard.writeText(text);}"
    "else{const range=document.createRange();range.selectNodeContents(node);"
    "const selection=window.getSelection();selection.removeAllRanges();"
    "selection.addRange(range);document.execCommand('copy');selection.removeAllRanges();}"
    "label.textContent=t('copied');setTimeout(()=>{label.textContent=t('copy');},1600);}"
    "catch(e){label.textContent=t('copyFailed');}};eye.onclick=()=>{passwordBox.type=passwordBox.type==='password'?'text':'password';updateEye();};apply();"
    "</script></body></html>";

static const char *status_text(int status)
{
    switch (status) {
    case 200: return "200 OK";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 429: return "429 Too Many Requests";
    case 500: return "500 Internal Server Error";
    case 502: return "502 Bad Gateway";
    default: return "500 Internal Server Error";
    }
}

static esp_err_t send_json(httpd_req_t *req, int status, cJSON *root)
{
    char *text;
    esp_err_t err;

    text = cJSON_PrintUnformatted(root);
    if (text == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_status(req, status_text(status));
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    err = httpd_resp_send(req, text, (ssize_t)strlen(text));
    cJSON_free(text);
    return err;
}

static esp_err_t send_error(httpd_req_t *req, int status, const char *code,
                            const char *message)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *error;
    esp_err_t err;

    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    error = cJSON_AddObjectToObject(root, "error");
    if (error != NULL) {
        cJSON_AddStringToObject(error, "code", code);
        cJSON_AddStringToObject(error, "message", message);
    }
    err = send_json(req, status, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t root_get(httpd_req_t *req)
{
    char pop[WOLBOX_POP_DIGITS + 1U];
    char *page;
    int written;
    size_t i;
    esp_err_t err;

    for (i = 0U; i < WOLBOX_POP_DIGITS; i++) {
        pop[i] = (char)('0' + s_pop.digits[i]);
    }
    pop[WOLBOX_POP_DIGITS] = '\0';

    /* Keep the large HTML out of the HTTP task stack. */
    page = (char *)malloc(PAGE_MAX);
    if (page == NULL) {
        return httpd_resp_send_500(req);
    }
    written = snprintf(page, PAGE_MAX, PAGE_FMT, pop);
    if ((written < 0) || ((size_t)written >= PAGE_MAX)) {
        free(page);
        return httpd_resp_send_500(req);
    }
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    err = httpd_resp_send(req, page, written);
    free(page);
    return err;
}

static esp_err_t redirect_handler(httpd_req_t *req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://" AP_IP "/");
    return httpd_resp_send(req, NULL, 0);
}

static esp_err_t favicon_handler(httpd_req_t *req)
{
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, NULL, 0);
}

static void stop_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(STOP_DELAY_MS));
    provisioning_stop();
    vTaskDelete(NULL);
}

static esp_err_t scan_get(httpd_req_t *req)
{
    wifi_mgr_ap_t networks[WIFI_MGR_SCAN_MAX];
    cJSON *root;
    cJSON *array;
    int count;
    int i;
    esp_err_t err;

    count = wifi_mgr_scan(networks, WIFI_MGR_SCAN_MAX);
    if (count < 0) {
        return send_error(req, 500, "INTERNAL", "scan failed");
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    array = cJSON_AddArrayToObject(root, "networks");
    if (array == NULL) {
        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }
    for (i = 0; i < count; i++) {
        cJSON *item = cJSON_CreateObject();
        if (item == NULL) {
            cJSON_Delete(root);
            return ESP_ERR_NO_MEM;
        }
        cJSON_AddStringToObject(item, "ssid", networks[i].ssid);
        cJSON_AddNumberToObject(item, "rssi", networks[i].rssi);
        cJSON_AddNumberToObject(item, "auth", networks[i].auth);
        cJSON_AddItemToArray(array, item);
    }
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t provision_post(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    char message[128];
    int received;
    cJSON *root;
    cJSON *response;
    const char *ssid;
    const char *password;
    const char *pop;
    const char *api_hex;
    uint8_t key[WOLBOX_API_KEY_SIZE];
    char generated_hex[WOLBOX_API_KEY_HEX_SIZE];
    bool has_key = false;
    bool show_key = false;
    char ip[16];
    esp_err_t err;

    if (s_config == NULL) {
        return send_error(req, 500, "INTERNAL", "provisioning not ready");
    }
    received = httpd_req_recv(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT", "empty body");
    }
    body[received] = '\0';

    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    ssid = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "ssid"));
    password = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "password"));
    pop = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "pop"));
    api_hex = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "api_key"));

    if ((ssid == NULL) || (password == NULL) || (pop == NULL)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "missing fields");
    }
    if ((strlen(ssid) == 0U) || (strlen(ssid) > 32U) ||
        (strlen(password) > 64U)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid SSID/password");
    }
    if (!wolbox_pop_verify(&s_pop, pop)) {
        cJSON_Delete(root);
        return send_error(req, 401, "UNAUTHORIZED", "invalid code");
    }
    if ((api_hex != NULL) && (api_hex[0] != '\0')) {
        if (!wolbox_api_key_from_hex(api_hex, key)) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT", "invalid API key");
        }
        has_key = true;
    }

    if (!wifi_mgr_connect_sta(ssid, password, PROVISION_TIMEOUT_MS)) {
        (void)snprintf(message, sizeof(message),
                       "No se pudo conectar (motivo %d). Comprueba 2,4 GHz, "
                       "SSID y contraseña.",
                       wifi_mgr_last_reason());
        cJSON_Delete(root);
        return send_error(req, 502, "NO_NETWORK", message);
    }

    if (!wolbox_config_service_seal(s_config, "wifi_pass",
                                    (const uint8_t *)password,
                                    strlen(password))) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not store WiFi password");
    }
    (void)snprintf(s_config->settings.wifi_ssid,
                   sizeof(s_config->settings.wifi_ssid), "%s", ssid);
    s_config->settings.wifi_configured = 1U;

    if (has_key) {
        if (!wolbox_config_service_set_api_key(s_config, key)) {
            cJSON_Delete(root);
            return send_error(req, 500, "INTERNAL", "could not store API key");
        }
    } else {
        uint8_t new_key[WOLBOX_API_KEY_SIZE];
        wolbox_random_bytes(new_key, sizeof(new_key));
        wolbox_api_key_to_hex(new_key, generated_hex);
        if (!wolbox_config_service_set_api_key(s_config, new_key)) {
            cJSON_Delete(root);
            return send_error(req, 500, "INTERNAL", "could not store API key");
        }
        show_key = true;
    }

    (void)wifi_mgr_get_ip(ip, sizeof(ip));
    response = cJSON_CreateObject();
    if (response == NULL) {
        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddStringToObject(response, "ip", ip);
    if (show_key) {
        cJSON_AddStringToObject(response, "api_key", generated_hex);
    }
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    cJSON_Delete(root);

    if (err == ESP_OK) {
        (void)xTaskCreate(stop_task, "prov_stop", 3072, NULL, 5, NULL);
    }
    return err;
}

static const httpd_uri_t s_root_uri = {
    .uri = "/", .method = HTTP_GET, .handler = root_get, .user_ctx = NULL};
static const httpd_uri_t s_provision_uri = {
    .uri = "/api/v1/provision", .method = HTTP_POST, .handler = provision_post,
    .user_ctx = NULL};
static const httpd_uri_t s_scan_uri = {
    .uri = "/api/v1/scan", .method = HTTP_GET, .handler = scan_get,
    .user_ctx = NULL};
static const httpd_uri_t s_redirect_uri = {
    .uri = "/generate_204", .method = HTTP_GET, .handler = redirect_handler,
    .user_ctx = NULL};
static const httpd_uri_t s_hotspot_uri = {
    .uri = "/hotspot-detect.html", .method = HTTP_GET,
    .handler = redirect_handler, .user_ctx = NULL};
static const httpd_uri_t s_favicon_uri = {
    .uri = "/favicon.ico", .method = HTTP_GET, .handler = favicon_handler,
    .user_ctx = NULL};

static bool start_http(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    config.max_uri_handlers = 8;
    config.stack_size = 12288;
    config.server_port = 80;
    config.lru_purge_enable = true;
    if (httpd_start(&s_httpd, &config) != ESP_OK) {
        s_httpd = NULL;
        return false;
    }
    if ((httpd_register_uri_handler(s_httpd, &s_root_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_provision_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_scan_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_redirect_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_hotspot_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_favicon_uri) != ESP_OK)) {
        (void)httpd_stop(s_httpd);
        s_httpd = NULL;
        return false;
    }
    return true;
}

static int build_dns_response(const uint8_t *query, int query_len,
                              uint8_t *response, int capacity)
{
    int pos = 12;
    int qend;
    int out;

    if ((query == NULL) || (response == NULL) || (query_len < 12) ||
        ((query[2] & 0x80U) != 0U)) {
        return 0;
    }
    while ((pos < query_len) && (query[pos] != 0U)) {
        if (query[pos] > 63U) {
            return 0;
        }
        pos += (int)query[pos] + 1;
    }
    if ((pos + 5) > query_len) {
        return 0;
    }
    qend = pos + 5;
    if ((qend + 16) > capacity) {
        return 0;
    }
    (void)memcpy(response, query, (size_t)qend);
    response[2] |= 0x80U;
    response[3] |= 0x80U;
    response[6] = 0U;
    response[7] = 1U;
    response[8] = 0U;
    response[9] = 0U;
    response[10] = 0U;
    response[11] = 0U;
    out = qend;
    response[out++] = 0xC0U;
    response[out++] = 0x0CU;
    response[out++] = 0x00U;
    response[out++] = 0x01U;
    response[out++] = 0x00U;
    response[out++] = 0x01U;
    response[out++] = 0x00U;
    response[out++] = 0x00U;
    response[out++] = 0x00U;
    response[out++] = 0x3CU;
    response[out++] = 0x00U;
    response[out++] = 0x04U;
    response[out++] = 192U;
    response[out++] = 168U;
    response[out++] = 4U;
    response[out++] = 1U;
    return out;
}

static void dns_task(void *arg)
{
    int sock;
    struct sockaddr_in addr;
    struct timeval timeout = {.tv_sec = 1, .tv_usec = 0};

    (void)arg;
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        vTaskDelete(NULL);
        return;
    }
    (void)setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout,
                     sizeof(timeout));
    (void)memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(53);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(sock);
        vTaskDelete(NULL);
        return;
    }
    s_dns_sock = sock;
    ESP_LOGI(TAG, "captive DNS on :53");

    while (s_active) {
        uint8_t query[512];
        uint8_t response[512];
        struct sockaddr_in from;
        socklen_t from_len = sizeof(from);
        int received = recvfrom(sock, query, sizeof(query), 0,
                                (struct sockaddr *)&from, &from_len);
        if (received <= 0) {
            continue;
        }
        int response_len = build_dns_response(query, received, response,
                                              sizeof(response));
        if (response_len > 0) {
            (void)sendto(sock, response, (size_t)response_len, 0,
                         (struct sockaddr *)&from, from_len);
        }
    }
    if (s_dns_sock == sock) {
        s_dns_sock = -1;
    }
    close(sock);
    vTaskDelete(NULL);
}

static void ap_timeout(void *arg)
{
    (void)arg;
    ESP_LOGW(TAG, "AP window expired");
    provisioning_stop();
}

static bool start_timer(void)
{
    if (s_ap_timer == NULL) {
        const esp_timer_create_args_t args = {
            .callback = &ap_timeout,
            .name = "ap_window",
        };
        if (esp_timer_create(&args, &s_ap_timer) != ESP_OK) {
            s_ap_timer = NULL;
            return false;
        }
    }
    return esp_timer_start_once(s_ap_timer, AP_WINDOW_US) == ESP_OK;
}

void provisioning_stop(void)
{
    if (!s_active) {
        return;
    }
    s_active = false;
    if (s_ap_timer != NULL) {
        (void)esp_timer_stop(s_ap_timer);
    }
    if (s_dns_sock >= 0) {
        close(s_dns_sock);
        s_dns_sock = -1;
    }
    if (s_httpd != NULL) {
        (void)httpd_stop(s_httpd);
        s_httpd = NULL;
    }
    (void)wifi_mgr_stop_ap();
    if (s_config != NULL) {
        (void)wolbox_api_server_start(s_config);
        if (!telegram_start(s_config)) {
            ESP_LOGW(TAG, "Telegram start failed after provisioning");
        }
        if (!worker_start(s_config)) {
            ESP_LOGW(TAG, "Worker start failed after provisioning");
        }
    }
    ESP_LOGI(TAG, "provisioning stopped");
}

bool provisioning_start(wolbox_config_service_t *config)
{
    uint8_t mac[6];
    uint8_t random[WOLBOX_POP_DIGITS];
    esp_err_t err;

    if (config == NULL) {
        return false;
    }
    if (s_active) {
        return true;
    }
    s_config = config;
    if (!wifi_mgr_init()) {
        return false;
    }
    err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        return false;
    }
    (void)snprintf(s_ap_ssid, sizeof(s_ap_ssid), "%s%02X%02X", AP_SSID_PREFIX,
                   mac[4], mac[5]);
    if (!wifi_mgr_start_ap(s_ap_ssid)) {
        return false;
    }

    wolbox_random_bytes(random, sizeof(random));
    wolbox_pop_generate(&s_pop, random);
    s_active = true;

    if (!start_http()) {
        s_active = false;
        (void)wifi_mgr_stop_ap();
        return false;
    }
    if (xTaskCreate(dns_task, "captive_dns", 4096, NULL, 4, NULL) != pdPASS) {
        ESP_LOGW(TAG, "could not start captive DNS");
    }
    if (!start_timer()) {
        ESP_LOGW(TAG, "could not start AP window timer");
    }

    ESP_LOGI(TAG, "AP %s at %s; PoP shown in the portal", s_ap_ssid, AP_IP);
    return true;
}

bool provisioning_connect_saved(wolbox_config_service_t *config)
{
    uint8_t password[65];
    size_t password_len = sizeof(password) - 1U;
    bool connected;

    if (config == NULL) {
        return false;
    }
    if (!wifi_mgr_init()) {
        return false;
    }
    if (!wolbox_config_service_open(config, "wifi_pass", password,
                                    &password_len)) {
        return false;
    }
    if (password_len >= sizeof(password)) {
        (void)memset(password, 0, sizeof(password));
        return false;
    }
    password[password_len] = '\0';
    connected = wifi_mgr_connect_sta(config->settings.wifi_ssid,
                                     (const char *)password,
                                     PROVISION_TIMEOUT_MS);
    (void)memset(password, 0, sizeof(password));
    if (connected) {
        char ip[16];
        if (wifi_mgr_get_ip(ip, sizeof(ip))) {
            ESP_LOGI(TAG, "saved WiFi connected as %s", ip);
        }
    }
    return connected;
}

bool provisioning_boot(wolbox_config_service_t *config)
{
    if (config == NULL) {
        return false;
    }
    if ((config->settings.wifi_configured != 0U) &&
        (config->settings.wifi_ssid[0] != '\0')) {
        if (provisioning_connect_saved(config)) {
            return true;
        }
        ESP_LOGW(TAG, "saved WiFi failed; starting provisioning AP");
    }
    return provisioning_start(config);
}

bool provisioning_is_active(void)
{
    return s_active;
}
