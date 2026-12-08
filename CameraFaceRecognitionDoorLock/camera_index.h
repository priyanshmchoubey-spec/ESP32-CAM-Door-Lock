#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Door camera</title><h1>Door camera</h1>
<img id="view" width="320" height="240" alt="Latest door-camera frame">
<p>To enroll, press the button on the device and follow the serial monitor.</p>
<script>
const view = document.getElementById('view');
function refresh() { view.src = '/capture?t=' + Date.now(); }
view.onload = () => setTimeout(refresh, 300);
view.onerror = () => setTimeout(refresh, 1500);
refresh();
</script></html>)HTML";
