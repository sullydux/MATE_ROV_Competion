#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h> 
#include <QuickPID.h>
#include <string>
#include <cmath>
#include "MS5837.h"
#include <BH1750.h>
#include <sys/time.h>
#include <time.h>

/*
Hello dear readers of this code. This will be my only comment.
Webpage: http://192.168.4.1

ESP32-Connector:
Black: GND
Red: 3V3
Green: D22
Yellow: D21

Connectors:
red: 3V3
black: GND
white: D22
blue: D21

Bar 02:
red: 3V3
black: GND
green: D22
white: D21

Light:
red: 3V3
black: GND
green: D22
yellow: D21

Good luck furture viewers/editors.
*/

String Number_of_Company = "Unknown";

const char* ssid     = "NSA Van 37";
const char* password = "Hard-Pass";
const int servoPin = 13;
int on_mission = 0;
int go = 0;
int messurement_number = 0;
int pump = 0;
const int DATA_COUNT = 16;
struct part_data {
	String Number_De_Company = Number_of_Company;
	String Zulu_Time;
	float Pressure = 0.0;
	float Depth = 0.0;
	float Sun_Levels = 0.0;
	float Temperature = 0.0;
};
float Kp = 1.0, Ki = 0.0, Kd = 3.0;                    // tune
float Setpoint = 0.0, Input = 0.0, Output = 0.0;
float depth_tol = 0.3;                                 // tune
unsigned long HOLDMS = 500;
unsigned long reached = 0;
unsigned long leave = 0;
long fill_time = 20000.0, empty_time = -20000.0;            // tune, make it bit shorter so saftey
long fill_empty_time = 0.0;
QuickPID myPID(&Input, &Output, &Setpoint);
part_data data[DATA_COUNT];
MS5837 sensor;
BH1750 lightMeter;
WebServer server(80);
int reverse = 1;                                       // tune
Servo myservo;

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html>
<head>
	<meta name="viewport" content="width=device-width, initial-scale=1">
	<title>ESP32 Float Web Server</title>
	<link rel="icon" href="data:,">
	<style>
		:root { color-scheme: dark; }
		html { font-family: monospace; display: inline-block; margin: 0px auto; text-align: center; }
		.button { background-color: #60a5fa; border: none; color: white; padding: 16px 40px;
			font-size: 32px; margin: 2px; cursor: pointer; }
		table { border-collapse: collapse; }
		th, td { border: 1px solid #444; padding: 0.5rem; min-width: 2rem; text-align: center; }
	</style>
</head>
<body>
	<h1>ESP32 Float Web Server</h1>
	<p><button class="button" data-name="Start_Mission">Start Mission</button></p>
	<p><button class="button" data-name="Reload">Reload Chart</button></p>
	<p><button class="button" data-name="Reset">Reset Data (no confirmation)</button></p>
	<p><button class="button" data-name="Emergency_Emergency_Emergency">Insert Emergency Data</button></p>
	<script>
		const keys = ["company", "zulu", "pressure", "depth", "light", "temp"];
		function fill(d) {
			const rows = document.querySelectorAll("table tr");
			d.data.forEach((e, c) => keys.forEach((k, r) => {
				rows[r + 1].cells[c + 1].textContent = e[k];
			}));
		}
		document.querySelectorAll("button").forEach(b => {
			b.onclick = () => {
				const url = "/" + b.dataset.name + (b.dataset.name === "Start_Mission" ? "?t=" + Date.now() : "");
				fetch(url)
					.then(r => b.dataset.name === "Reload" ? r.json().then(fill) : null)
					.catch(() => {});
			};
		});
	</script>
	<table>
		<tr>
			<th>Depth: </th>
			<th>-2M Way Down</th><th>-2M Way Down</th><th>-2M Way Down</th><th>-2M Way Down</th><th>-2M Way Down</th><th>-2M Way Down</th><th>-2M Way Down</th><th>-4M</th><th>-3.5M</th><th>-3M</th><th>-2.5M</th><th>-2M</th><th>-1.5M</th><th>-1M</th><th>-0.5M</th><th>0M</th>
		</tr>
		<tr>
			<th>Company Number</th>
			<td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td>
		</tr>
		<tr>
			<th>Zulu Time</th>
			<td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td>
		</tr>
		<tr>
			<th>Pressure</th>
			<td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td>
		</tr>
		<tr>
			<th>Depth</th>
			<td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td>
		</tr>
		<tr>
			<th>Light</th>
			<td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td>
		</tr>
		<tr>
			<th>Temperature</th>
			<td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td>
		</tr>
	</table>
</body>
</html>
)rawliteral";

void setClockFromMs(uint64_t ms) {
	struct timeval tv;
	tv.tv_sec = (time_t)(ms / 1000ULL);
	tv.tv_usec = (suseconds_t)((ms % 1000ULL) * 1000ULL);
	settimeofday(&tv, NULL);
}

String utcNow() {
	time_t now;
	time(&now);
	if (now < 1700000000) return "Not synced";
	struct tm t;
	gmtime_r(&now, &t);
	char buf[24];
	strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &t);
	return String(buf);
}

void handleRoot() {
	server.send_P(200, "text/html", PAGE);
}

void Start_Mission() {
	Serial.println("Start_Mission");
	messurement_number = 0;
	if (server.hasArg("t")) {
		setClockFromMs(strtoull(server.arg("t").c_str(), NULL, 10));
	}
	server.send(200, "text/plain", "'Things are now set in motion that cannot be undone' - Gandalf");
	on_mission = 1;
	Output = 0;
	myPID.Initialize();

	Goto(0.0, false);
	Stay(150);
	for (int i = 0; i <7; i++) {
		Goto(2.0, true);
		Stay(1000);
	}
	Goto(4.0, true);
	Stay(150);
	Goto(3.5, true);
	Stay(150);
	Goto(3.0, true);
	Stay(150);
	Goto(2.5, true);
	Stay(150);
	Goto(2.0, true);
	Stay(150);
	Goto(1.5, true);
	Stay(150);
	Goto(1.0, true);
	Stay(150);
	Goto(0.5, true);
	Stay(150);
	Goto(0.0, true);
	Stay(200);

	on_mission = 0;
	myservo.writeMicroseconds(1500);
	messurement_number = 0;
	return;
}

void Goto(float depth, bool messure) {
	sensor.read();
	Input = sensor.depth();
	Setpoint = depth;
	leave = 0;
	int pump_moving = 0;
	unsigned long old_time = millis();
	reached = 0;
	pump = 0;
	while (leave == 0) {
		sensor.read();
		Input = sensor.depth();

		if (pump_moving > 0){
			fill_empty_time += millis() - old_time;
		}
		else if (pump_moving < 0){
			fill_empty_time -= millis() - old_time;
		}
		else {
			fill_empty_time += 0.0;
		}

		myPID.Compute();
		if (Output * reverse > 0){
			pump = 1;
		}
		else if (Output * reverse < 0){
			pump = -1;
		}
		else{
			pump = 0;
		}

		if (fill_empty_time <= fill_time && pump > 0){
			myservo.writeMicroseconds(pump * 500 + 1500);
			pump_moving = 1;
		}
		if (fill_empty_time >= empty_time && pump < 0){
			myservo.writeMicroseconds(pump * 500 + 1500);
			pump_moving = -1;
		}
		if (fill_empty_time > fill_time && pump > 0){
			myservo.writeMicroseconds(1500);
			pump_moving = 0;
		}
		if (fill_empty_time < empty_time && pump < 0){
			myservo.writeMicroseconds(1500);
			pump_moving = 0;
		}
		if (pump == 0) {
			myservo.writeMicroseconds(1500);
			pump_moving = 0;
		}
		old_time = millis();

		if (fabs(Setpoint - Input) < depth_tol) {
			if (reached == 0) {
				reached = millis();
			}
			else if (millis() - HOLDMS > reached) {
				leave = 1;
			}
			else {
				leave = 0;
			}
		}
		else {
			reached = 0;
		}
	}
	if (messure) {
		Messure();
	}
	myservo.writeMicroseconds(1500);
}

void Stay(unsigned long time) {
	sensor.read();
	Input = sensor.depth();
  int pump_moving = 0;
  unsigned long old_time = millis();
	pump = 0;
	unsigned long start = millis();
	while (millis() - start < time) {
    sensor.read();
    Input = sensor.depth();

    if (pump_moving > 0){
      fill_empty_time += millis() - old_time;
    }
    else if (pump_moving < 0){
      fill_empty_time -= millis() - old_time;
    }
    else {
      fill_empty_time += 0.0;
    }

    myPID.Compute();
    if (Output * reverse > 0){
      pump = 1;
    }
    else if (Output * reverse < 0){
      pump = -1;
    }
    else{
      pump = 0;
    }

    if (fill_empty_time <= fill_time && pump > 0){
      myservo.writeMicroseconds(pump * 500 + 1500);
      pump_moving = 1;
    }
    if (fill_empty_time >= empty_time && pump < 0){
      myservo.writeMicroseconds(pump * 500 + 1500);
      pump_moving = -1;
    }
    if (fill_empty_time > fill_time && pump > 0){
      myservo.writeMicroseconds(1500);
      pump_moving = 0;
    }
    if (fill_empty_time < empty_time && pump < 0){
      myservo.writeMicroseconds(1500);
      pump_moving = 0;
    }
    if (pump == 0) {
      myservo.writeMicroseconds(1500);
      pump_moving = 0;
    }
    old_time = millis();
	}
	myservo.writeMicroseconds(1500);
}

void Messure() {
	sensor.read();
	data[messurement_number].Sun_Levels = lightMeter.readLightLevel();
	data[messurement_number].Pressure = sensor.pressure();
	data[messurement_number].Depth = sensor.depth();
	data[messurement_number].Temperature = sensor.temperature();
	data[messurement_number].Zulu_Time = utcNow();
	messurement_number++;
}

void Reload() {
	Serial.println("Reload");
	String json = "{\"data\":[";
	for (int i = 0; i < DATA_COUNT; i++) {
		if (i > 0) json += ",";
		json += "{\"company\":\"" + data[i].Number_De_Company + "\"";
		json += ",\"zulu\":\"" + data[i].Zulu_Time + " UTC time\"";
		json += ",\"pressure\":\"" + String(data[i].Pressure * 100.0, 0) + " Pa\"";
		json += ",\"depth\":\"" + String(data[i].Depth, 2) + " M\"";
		json += ",\"light\":\"" + String(data[i].Sun_Levels, 2) + " Lux\"";
		json += ",\"temp\":\"" + String(data[i].Temperature, 2) + " C\"";
		json += "}";
	}
	json += "]}";
	server.send(200, "application/json", json);
}

void Reset() {
	Serial.println("Reset");
	Serial.println("");
	Serial.println("IP address: ");
	Serial.println(WiFi.softAPIP());
	server.send(200, "text/plain", "Warning - Data has been completely and uterly swept into the trash can - Warning");
	for (int i = 0; i < DATA_COUNT; i++){
		data[i].Number_De_Company = Number_of_Company;
		data[i].Zulu_Time = "0000-00-00 00:00:00";
		data[i].Depth = 0.0;
		data[i].Pressure = 0.0;
		data[i].Sun_Levels = 0.0;
		data[i].Temperature = 0.0;
	}
}

void Reset_Data() {
	for (int i = 0; i < DATA_COUNT; i++){
		data[i].Number_De_Company = Number_of_Company;
		data[i].Zulu_Time = "0000-00-00 00:00:00";
		data[i].Depth = 0.0;
		data[i].Pressure = 0.0;
		data[i].Sun_Levels = 0.0;
		data[i].Temperature = 0.0;
	}
}

void Emergency_Emergency_Emergency() {
	Serial.println("Emergency_Emergency_Emergency");
	server.send(200, "text/plain", "Warning - Emergency Data has been loaded - Warning");
	for (int i = 0; i < DATA_COUNT; i++){
		data[i].Number_De_Company = Number_of_Company;
		data[i].Zulu_Time = "2038-01-19 03:14:06";
		data[i].Depth = 4294967296;
		data[i].Pressure = 65536.0;
		data[i].Sun_Levels = 256.0;
		data[i].Temperature = 16.0;
	}
}

void handleNotFound() {
	server.send(404, "text/plain", "Not found");
}

void setup() {
	Serial.begin(115200);
	Wire.begin();
	sensor.init();
	sensor.setModel(MS5837::MS5837_02BA);
	sensor.setFluidDensity(997); // freshwater kg/m^3; 1029 for seawater
	lightMeter.begin();

	WiFi.softAP(ssid, password);

	server.on("/", handleRoot);
	server.on("/Start_Mission", Start_Mission);
	server.on("/Reload", Reload);
	server.on("/Reset", Reset);
	server.on("/Emergency_Emergency_Emergency", Emergency_Emergency_Emergency);
	server.onNotFound(handleNotFound);
	server.begin();
	myservo.setPeriodHertz(50);
	myservo.attach(servoPin, 1000, 2000);
	myservo.writeMicroseconds(1500);
	myPID.SetOutputLimits(-1, 1);
	myPID.SetTunings(Kp, Ki, Kd);
	myPID.SetMode(myPID.Control::automatic);


	Reset_Data();
}

void loop() {
	server.handleClient();
}