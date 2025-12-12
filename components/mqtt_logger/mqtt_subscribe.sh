mosquitto_sub \
    -h test.mosquitto.org \
    -p 8883 \
    -t "PTE-MIK/weather-station" \
    --cafile mosquitto.org.crt \
    -V mqttv311 \
    -d
