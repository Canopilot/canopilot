[Español](leer-graficos-y-afinar.md) · **English**

# Reading the charts and tuning the control

Three pictures that keep showing up in Charts: a device that switches on and off too often, one that cannot keep up and
a target set wrong. What to look at in each and what to change.

## 1. Set up the chart

1. In Charts, choose **6 h** to see the starts up close, or **24 h** for the whole day.
2. In **What to show**: in **Measurements**, the point the climate watches; in **Output events**, the output it drives.
   Tap **View chart**.
3. Tap the output's lane, outside a band: its on-times are marked over the curve. Tap one of them: it says from what
   time to what time it was on and why.

**You should see:**

- The curve over the day and night background, and below it one lane per output, with the total on-time in the range.
- The climate band, shaded: it turns on at one edge and off at the other. Tap it and it says at what value it turns on
  and at which it turns off. It appears with a single active climate for that variable, if it watches a single point
  and that point is on the chart.

The band is the total width, centered on the target: with 60 % RH and a band of 5, the dehumidifier turns on at 62.5 %
and off at 57.5 % ([SISTEMA §5.4](../docs/SISTEMA.en.md#54-climate-and-co₂-controllers)).

## 2. A device that switches on and off too often

**What it looks like:** in its lane, many short on-times, one after the other. The curve goes back and forth from one
edge of the band to the other within a few minutes.

**What to adjust**, from the simplest to the finest:

1. **The band.** In Control → Climate, **Edit**, raise the **Total band**: wider, more time between starts. It does not
   go below 2 °C, 5 points of RH, 0.2 kPa or 100 ppm; narrower, the device would switch on and off with the sensor's
   noise.
2. **Average the measurement.** In **Advanced**, tick it and choose the minutes, from 2 to 30. It delays the reaction by
   about half the window. If the back-and-forth has a fixed period, like a dehumidifier against the split's cycle, use a
   window equal to that period. Not on the CO₂ valve: it overdoses.
   Next to it, **Fixed cycle** is for the opposite case: long stretches that overshoot the band on both sides. It evens
   out the curve, but adds starts, up to one per cycle.
3. **Minimum on and Minimum off.** On a node with its own outputs, such as the Power node, each output has its own
   ([Running cap](usar-el-master.en.md#running-cap-maximum-duty)). The output stays on or off at least that long, even
   if the climate asks for the opposite; in exchange, the curve may go a little past the edge.
4. **Compressor protection.** On a dehumidifier or an air conditioner it comes ticked: the compressor does not start
   again until 3 min after it stopped. Leave it, unless the device already protects itself
   ([Compressor protection](usar-el-master.en.md#compressor-protection)). From the factory, that output stays on 5 min
   and off 5 min at least, and the web does not let the off time go below 3 min (180 s). If the device's manual asks
   for more, raise **Minimum off**.

**You should see:** in the same range, fewer and longer on-times.

## 3. A device that cannot keep up

**What it looks like:** the lane stays on for almost the whole range, and the total gets close to the hours in the
range. The curve stays outside the band, on the side the device has to correct, and does not come back. In **Day/night
statistics**, **In band** is low and the **Average** is far from the **Target**. Usually `Yesterday the dehumidifier was
on 94 % of the time…` (from the factory, from 90 % of the day) and `Humidity above target` arrive ([Alerts](avisos.en.md)).

**What to adjust:**

1. The band does not fix it: the device is already on.
2. Check the device: it may be switched off, have a full tank or a fault.
3. If the output has a **Running cap**, it makes it worse: when it reaches the cap, it rests even if the climate keeps
   asking for it. Set it only if the device's manual asks for rests; 0 is no cap.
4. If the device works and is not enough, add another one on another output, in the same climate, with **Add output**.

**You should see:** the lane cuts again, with gaps between on-times, and the curve goes back into the band.

## 4. A target set wrong

**What it looks like:** the device switches on and off fine and the curve stays inside the band, but the band is at a
value other than the one you want. Or there is no band and the lane says «no changes in the range».

**What to check:**

1. Tap the band: it says at what value it turns on and off, and whether it is the day or the night one.
2. In **Day/night statistics**, **Target** is the phase's. If the band is not centered there, the target comes from
   somewhere else: step 3.
3. In Control → Climate, the card says the target and where it comes from, «fixed» or «from the phase»:
   - **Fixed:** in **Edit**, the **Target** applies to the active phase and the current period, day or night; empty,
     it follows the phase. Those of the other phases, in **Advanced** › **Target per phase**.
   - **From the phase:** correct it in More → Crop → Phases ([Adjust a phase](usar-el-master.en.md#adjust-a-phase)).
     With a **Climate ramp** or **Blend climate and light level**, it changes day by day.
4. **No band and the output still:** if the humidity climate says «the phase controls by VPD» or «the phase controls by
   RH», it does not regulate: change **Humidity by** on the phase, or what the climate **Watches**.
5. **Daytime with the night target:** if the master does not know whether there is light, for example after starting
   without a valid time, the night one applies. Check the clock ([Assembling the master](armar-el-master.en.md#stage-b--the-clock)).

**You should see:** the band at the value you chose and the curve inside it.

## Keep reading

- [Using the master › Charts](usar-el-master.en.md#charts).
- [How do I build the crop plan by phases?](recorrido-fases.en.md).
- [Alerts: what each one means and what to do](avisos.en.md).
