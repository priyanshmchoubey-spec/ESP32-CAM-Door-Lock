ESP32-CAM Face Recognition Door Lock
This Arduino prototype uses an AI Thinker ESP32-CAM to recognize enrolled faces and control a door-lock relay. The board processes camera frames locally, so it can unlock the door with Wi-Fi off. Enrolled faces stay in flash memory across restarts.
How it works
1. Enroll a face. Press the physical enrollment button and face the camera. The board collects five aligned samples within 30 seconds and saves a face template. The Serial Monitor shows progress.
2. Activate the relay. When the camera recognizes an enrolled face, the relay turns on for five seconds. The green LED lights during activation, and the red LED lights when the relay returns to idle.
3. Re-arm for the next visit. Staying in view triggers a single unlock. Before another match can activate the relay, the camera must see an empty scene for at least two seconds.
An optional password-protected page displays camera snapshots over a local Wi-Fi network. The camera continues checking faces when the browser is closed.