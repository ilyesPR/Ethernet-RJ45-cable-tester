# Ethernet-RJ45-cable-tester
a simple Ethernet cable tester I made as a pass time during my studies as a networks and artificial intelligence engineering student.
I'll be working on this project whenever I find a cool new feature to implement and anyone is free to tell me if they found a better way to do something I've done.

# How the tester works:
The PCB has two ports A and B, port A pulls the pins high (meaning it sends a voltage through each pin of the port) and port B waits for the voltage and registers where it found it to be high. This allows you to test if the cable is straight through or cross over and on which pins, and you can also know which cables are shorting and which are open.
The micro-controller I used is a wamos lolin32 lite (esp32): picture below.

<img width="510" height="392" alt="image" src="https://github.com/user-attachments/assets/b8c4fec3-1e6d-41dc-8258-bad68ccdcbe4" />

This picture below is an i2c gpio extender (it allows me to have more pins on the micro-controller).

<img width="1200" height="800" alt="image" src="https://github.com/user-attachments/assets/d607817b-3e26-45ba-bb0c-ab329c7786d1" />

This one is a simple OLED display, a 0.96inch one.

<img width="962" height="962" alt="image" src="https://github.com/user-attachments/assets/977d961c-a61c-4104-a3e1-2381a21faec2" />

Here is a video showing how it functions:

https://youtube.com/shorts/ufXj74Ca0VM
