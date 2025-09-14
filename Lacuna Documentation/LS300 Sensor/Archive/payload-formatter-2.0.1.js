function decodeUplink(input) {
  var warnings = [];
  var errors = [];
  var decoded = {};
  // please note that the Google Spreadsheet can be accessed publicly 
  // uncomment the line below to include GNSS position in the Google Spreadsheet
  // decoded.showPosition = 1;

  if (input.bytes.length >= 6 && input.fPort == 1) {
    var index = 0;

    // Read data from buffer
    var version = input.bytes[index++];
    var counter = input.bytes[index++];

    var time =
      (input.bytes[index++] << 24) |
      (input.bytes[index++] << 16) |
      (input.bytes[index++] << 8) |
      input.bytes[index++];
    decoded.time = new Date(time*1000).toISOString();

    var hoursUptime = input.bytes[index++];
    decoded.hoursUptime = hoursUptime;

    var almanacValidFrom =
      (input.bytes[index++] << 24) |
      (input.bytes[index++] << 16) |
      (input.bytes[index++] << 8) |
      input.bytes[index++];
    decoded.almanacValidFrom =  new Date(almanacValidFrom*1000).toISOString();

    var satId = input.bytes[index++];
    decoded.satId = satId;

    var temperature =
      (input.bytes[index++] << 8) | input.bytes[index++];
    if (temperature >= 0x8000) temperature = -(0x10000 - temperature);
    decoded.temperature = temperature / 100.0;

    var pressure =
      (input.bytes[index++] << 8) | input.bytes[index++];
    decoded.pressure = pressure;

    var humidity = input.bytes[index++];
    decoded.humidity = humidity;

    var batteryVoltage =
      (input.bytes[index++] << 8) | input.bytes[index++];
    decoded.batteryVoltage = batteryVoltage / 1000.0;

    var booleanData1 = input.bytes[index++];
    decoded.booleanData1 = booleanData1;
	decoded.hall=(booleanData1&0x01)?true:false;
	decoded.userButton=(booleanData1&0x02)?true:false;

    // Check if there is additional GNSS data
    if (input.bytes.length > index) {
      var latitude =
        (input.bytes[index++] << 16) |
        (input.bytes[index++] << 8) |
        input.bytes[index++];
      decoded.latitude = (latitude - 900000.0) / 10000.0;

      var longitude =
        (input.bytes[index++] << 16) |
        (input.bytes[index++] << 8) |
        input.bytes[index++];
      decoded.longitude = (longitude- 1800000) / 10000.0;

      var altitude =
        (input.bytes[index++] << 8) |
        input.bytes[index++];
      decoded.altitude = altitude / 10.0;

      var heading =
        (input.bytes[index++] << 8) |
        input.bytes[index++];
      decoded.heading = heading / 100.0;

      var speed =
        (input.bytes[index++] << 8) |
        input.bytes[index++];
      decoded.speed = speed / 100.0;

      var gnssDataTimestamp =
        (input.bytes[index++] << 24) |
        (input.bytes[index++] << 16) |
        (input.bytes[index++] << 8) |
        input.bytes[index++];
      decoded.gnssDataTimestamp = new Date(gnssDataTimestamp*1000).toISOString();
    }

    // Assign decoded values to the output object
    decoded.version = version;
    decoded.counter = counter;

    decoded.length = input.bytes.length;
  } else {
    warnings.push("Invalid data received");
  }

  return {
    data: {
      raw: input.bytes,
      decoded: decoded,
    },
    warnings: warnings,
    errors: errors,
  };
}