# The prompts that changed the investigation

Selected verbatim excerpts from the owner's messages, in conversation order. The headings and explanations are retrospective. This is a partial transcript. The original owner accepted losing this particular drive.

### Could we run our own code?

> dude answer me can you write from scratch random ass code and execute it on spi

> that should be number 1 priority - DOING CRAZY FIRMWARE CODE SHIT EXPERIMENTING WILDLY

We used temporary controller code for measurements and kept the final persistent change in NAND. The SPI contents stayed unchanged during the successful repair.

### One hardware detail mattered every time we rebooted

> btw our rom mode pads are bridged keep in mind

A service-mode response proved that the controller was reachable. A normal boot required removing the bridge with mains disconnected.

### Run experiments in batches

> yeah brute force this motherfucker 1000 combinations 10k combinations i dont care

The controller ran a batch of 1,000. The uniform results pushed the investigation toward the code path shared by every combination.

### Separate the flag from the underlying failure

> are we sure calibration literally failed or maybe its just a flag, any chance calibration succeeded but we just have a flag that fucks us up
>
> any way to know if calibration is real
>
> any chance even failed calibration can run just fine we can ignore this flag
>
> if so can we write custom firmware that just ignores that flag and continues

> what is calibration can we ignore it

> can we be like hey heres firmware here a timings fuck calibration just run this crap

The raw error was reproducible. Selecting a different startup path let us test whether the rest of the controller could work without that step.

### Compare the two clock profiles

> did we try 2 timings from SSDMP package or only 1

> yeah but 533 would be faster yes

The stronger evidence for 533 MHz came from the measured timing windows. We didn't benchmark bandwidth.

### Prove the data survived

> turned back on

> powered back on after psu off no bridge

The first boot exposed the full namespace. The second proved that all five samples survived power loss.

[Back to the story](README.md)
