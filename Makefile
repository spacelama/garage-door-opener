ESP_ADDR=shed
ESP_PORT=8266
ESP_PWD=
BOARD=d1_mini

include $(HOME)/Arduino/makeEspArduino/makeEspArduino.mk

.DEFAULT_GOAL := ota
