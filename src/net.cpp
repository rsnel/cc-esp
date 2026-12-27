// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
/* WiFi, OTA, MQTT with a console, and Home Assistant discovery */
#include <ESP8266WiFi.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include "config.h"
#include "secrets.h"
#include "log.h"
#include "store.h"
#include "net.h"

#define TOPIC_STATUS	NODE_NAME "/status"
#define TOPIC_TOTAL	NODE_NAME "/ah_total"
#define TOPIC_CURRENT	NODE_NAME "/current"
#define TOPIC_BOOT	NODE_NAME "/boot"
#define TOPIC_PROBLEM	NODE_NAME "/problem"
#define TOPIC_RSSI	NODE_NAME "/wifi_signal"
#define TOPIC_CON_IN	NODE_NAME "/console/in"
#define TOPIC_CON_OUT	NODE_NAME "/console/out"
#define TOPIC_HA_STATUS	"homeassistant/status"

static WiFiClient client;
static PubSubClient mqtt(client);
static cmd_cb_t cmd_cb;
static void (*ota_cb)();
static bool need_discovery, was_up;
static uint32_t last_attempt;

struct ha_entity {
	const char *kind, *id, *name, *topic;
	const char *more;	/* the rest of the JSON, ends with a comma */
};

static const struct ha_entity entities[] = {
	{ "sensor", "ah_total", "Tap total", TOPIC_TOTAL,
		"\"unit_of_meas\":\"Ah\",\"stat_cla\":\"total\","
		"\"sug_dsp_prc\":2,\"ic\":\"mdi:battery-minus\"," },
	{ "sensor", "current", "Tap current", TOPIC_CURRENT,
		"\"unit_of_meas\":\"A\",\"dev_cla\":\"current\","
		"\"stat_cla\":\"measurement\",\"sug_dsp_prc\":2," },
	{ "binary_sensor", "problem", "Tap measurement", TOPIC_PROBLEM,
		"\"dev_cla\":\"problem\",\"ent_cat\":\"diagnostic\"," },
	{ "sensor", "boot", "Boot counter", TOPIC_BOOT,
		"\"ent_cat\":\"diagnostic\",\"ic\":\"mdi:restart\"," },
	{ "sensor", "wifi_signal", "WiFi signal", TOPIC_RSSI,
		"\"unit_of_meas\":\"dBm\",\"dev_cla\":\"signal_strength\","
		"\"stat_cla\":\"measurement\",\"ent_cat\":\"diagnostic\"," },
};

static void publish_discovery()
{
	char topic[96], payload[512];

	for (const struct ha_entity &e : entities) {
		snprintf(topic, sizeof(topic), "homeassistant/%s/" NODE_NAME
				"/%s/config", e.kind, e.id);
		snprintf(payload, sizeof(payload),
				"{\"name\":\"%s\",\"uniq_id\":\"" NODE_NAME "_%s\","
				"\"stat_t\":\"%s\",%s"
				"\"avty_t\":\"" TOPIC_STATUS "\","
				"\"dev\":{\"ids\":[\"" NODE_NAME "\"],"
				"\"name\":\"" NODE_NAME "\","
				"\"mdl\":\"NodeMCU v3 + CS5460A\","
				"\"mf\":\"home-made\"}}",
				e.name, e.id, e.topic, e.more);
		mqtt.publish(topic, payload, true);
	}
}

static void on_message(char *topic, uint8_t *payload, unsigned int len)
{
	char buf[64];

	if (len >= sizeof(buf)) return;
	/* copy first: publishing reuses the buffer of PubSubClient */
	memcpy(buf, payload, len);
	while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) len--;
	buf[len] = 0;

	if (!strcmp(topic, TOPIC_CON_IN)) cmd_cb(buf);
	else if (!strcmp(topic, TOPIC_HA_STATUS) && !strcmp(buf, "online"))
		need_discovery = true;	/* HA has restarted */
}

void net_begin(cmd_cb_t cmd, void (*before_ota)())
{
	cmd_cb = cmd;
	ota_cb = before_ota;

	WiFi.persistent(false);
	WiFi.mode(WIFI_STA);
	WiFi.hostname(NODE_NAME);
	WiFi.setAutoReconnect(true);
	WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

	ArduinoOTA.setHostname(NODE_NAME);
	ArduinoOTA.setPassword(OTA_PASSWORD);
	ArduinoOTA.onStart([]() { logln("ota: started, connecting to the PC"); });
	ArduinoOTA.onEnd([]() {
		logln("ota: done, restarting");
		ota_cb();
	});
	ArduinoOTA.onError([](ota_error_t e) {
		logf("ota: failed, %s\n",
				e == OTA_AUTH_ERROR ? "wrong password" :
				e == OTA_BEGIN_ERROR ? "does not fit" :
				e == OTA_CONNECT_ERROR ? "cannot reach the PC "
				"(TCP 3233, firewall?)" :
				e == OTA_RECEIVE_ERROR ? "connection lost" :
				"image not accepted");
	});

	client.setTimeout(2000);
	mqtt.setServer(MQTT_BROKER, MQTT_PORT);
	mqtt.setSocketTimeout(2);
	mqtt.setBufferSize(640);
	mqtt.setCallback(on_message);
}

static bool mqtt_up()
{
	char boot[12];

	if (mqtt.connected()) return true;
	if (last_attempt && millis() - last_attempt < 10000) return false;
	last_attempt = millis() | 1;
	if (!mqtt.connect(NODE_NAME, MQTT_USER[0] ? MQTT_USER : NULL,
			MQTT_PASSWORD[0] ? MQTT_PASSWORD : NULL,
			TOPIC_STATUS, 0, true, "offline")) {
		/* -4 timeout, -2 no connection, 4/5 login refused */
		logf("mqtt: %s:%d failed, state %d\n", MQTT_BROKER, MQTT_PORT,
				mqtt.state());
		return false;
	}
	logln("mqtt: connected");
	snprintf(boot, sizeof(boot), "%u", set.boots);
	mqtt.publish(TOPIC_BOOT, boot, true);
	mqtt.publish(TOPIC_STATUS, "online", true);
	mqtt.subscribe(TOPIC_CON_IN);
	mqtt.subscribe(TOPIC_HA_STATUS);
	need_discovery = true;
	return true;
}

void net_loop()
{
	char line[200];
	int i;

	if (WiFi.status() != WL_CONNECTED) {
		if (was_up) logln("wifi: connection lost");
		was_up = false;
		return;
	}
	if (!was_up) {
		was_up = true;
		logf("wifi: connected, %s\n", WiFi.localIP().toString().c_str());
		ArduinoOTA.begin();
	}
	ArduinoOTA.handle();
	if (!mqtt_up()) return;
	if (need_discovery) {
		need_discovery = false;
		publish_discovery();
	}
	mqtt.loop();
	for (i = 0; i < 8 && mqtt.connected() &&
			log_next_line(line, sizeof(line)); i++)
		mqtt.publish(TOPIC_CON_OUT, line);
}

bool net_publish(const struct state *st)
{
	char buf[24];

	if (!mqtt.connected()) return false;
	snprintf(buf, sizeof(buf), "%.4f", st->ah);
	mqtt.publish(TOPIC_TOTAL, buf, true);
	/* nothing rather than nonsense */
	if (!isnan(st->amp)) {
		snprintf(buf, sizeof(buf), "%.3f", st->amp);
		mqtt.publish(TOPIC_CURRENT, buf);
	}
	mqtt.publish(TOPIC_PROBLEM, st->problem ? "ON" : "OFF", true);
	snprintf(buf, sizeof(buf), "%d", WiFi.RSSI());
	mqtt.publish(TOPIC_RSSI, buf);
	return true;
}

void net_status()
{
	logf("wifi %s, %s, %d dBm; mqtt %s\n",
			WiFi.status() == WL_CONNECTED ? "up" : "down",
			WiFi.localIP().toString().c_str(), WiFi.RSSI(),
			mqtt.connected() ? "up" : "down");
}
