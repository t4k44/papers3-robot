version := \
    `crudini --get platformio.ini project version`

build:
    pio run
    cp .pio/build/PaperS3/firmware.bin ~/Desktop/koneko-{{version}}.bin

@version:
    echo {{version}}
