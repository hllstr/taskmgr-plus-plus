// SPDX-License-Identifier: GPL-3.0-only
// Temperature ramps belong to the QA executable only. No load generator.
static void temperatureColorsCheck(void) {
    CHECK(temperature_level(-1) == 0 && temperature_level(69) == 1 && temperature_level(70) == 2 &&
          temperature_level(89) == 2 && temperature_level(90) == 3 && temperature_level(108) == 3);
    CHECK(temperatureTone(69.85) == 2 && temperatureTone(89.85) == 3);
    CHECK(thermalColors && ink[33] != ink[34] && ink[34] != ink[35] && ink[41] != ink[43]);
    Zone saved[N(zonesACPI)];
    memcpy(saved, zonesACPI, sizeof(saved));
    int oldN = knownZones, oldCpu = cpuZone, oldGraph = graphZone, oldMode = prefs.style_g, oldSpan = prefs.seconds_g;
    bool oldX270 = x270;
    double oldTemp = temp, oldBusy = busy;
    pageTo(1);
    prefs.seconds_g = 60;
    prefs.style_g = 0;
    x270 = true;
    knownZones = 0;
    cpuZone = -1;
    beginThermalSample();
    observeZone(L"\\_TZ.THM1", 94.85);
    metricsUI();
    remember();
    hit(56, false);
    paintGrid();
    CHECK(!cpu_graph() && lead[0].tone == 0 && front[2 * Wd + 7].u == L' ');
    knownZones = 0;
    busy = 24;
    const int curve[] = {53, 54, 56, 55, 53, 54, 58, 57, 59, 63, 65, 68, 71, 73, 77, 79, 76, 74, 72, 69,
                         66, 64, 62, 61, 63, 64, 67, 71, 73, 78, 81, 85, 88, 90, 92, 95, 93, 94, 91, 88,
                         85, 82, 79, 75, 72, 69, 68, 66, 65, 63, 62, 64, 65, 68, 71, 74, 76, 79, 78, 76};
    // A long gap and a complete turn through the 600-sample ring.
    history_gap(7200);
    each (i, 570)
        remember();
    each (i, N(curve)) {
        beginThermalSample();
        observeZone(L"\\_TZ.THM0", curve[i] - .15);
        metricsUI();
        remember();
    }
    toast(L"Demo    /    Simulated temperature history    /    60 seconds");
    each (m, 3) {
        prefs.style_g = m;
        paintGrid();
        int width = Wd - sw - 3, x = sw + 3, y = 6 + hwPlot;
        CHECK(front[2 * Wd + 7].c == 34 && front[2 * Wd + 2].c == 33);
        CHECK(front[y * Wd + x].c == 58 && front[y * Wd + x + width / 3].c == 57 &&
              front[y * Wd + x + 2 * (width / 3)].c == 59);
        unsigned mask = 0;
        for (int j = sw + 2; j < sw + width; j++) {
            Glyph g = front[(4 + hwPlot) * Wd + j];
            if (g.u != L' ' && g.c >= 41 && g.c <= 43)
                mask |= 1u << (g.c - 41);
        }
        CHECK(mask == 7);
        CHECK(hwRows[3].side[1].tone == 2 && hwRows[4].side[0].tone == 1 && hwRows[4].side[1].tone == 3);
        if (!m)
            snapshot("demo-temperature.bmp");
    }
    prefs.style_g = 0;
    hit(49, false);
    paintGrid();
    int ty = 4 + 3 * ((Ht - 5) / 4);
    CHECK(front[ty * Wd + sw + 12].c == 38);
    hit(50, false);
    paintGrid();
    CHECK(front[(6 + hwPlot) * Wd + sw + 3 + 2 * ((Wd - sw - 3) / 3)].c == 58);
    changeMini();
    paintGrid();
    CHECK(mini && front[2 * Wd + 7].c == 34);
    changeMini();
    paintGrid();
    hit(56, false);
    const int readings[] = {69, 70, 89, 90, 96, 60};
    const int tones[] = {1, 2, 2, 3, 3, 1};
    each (i, N(readings)) {
        beginThermalSample();
        observeZone(L"\\_TZ.THM0", readings[i] - .15);
        metricsUI();
        paintGrid();
        CHECK(front[2 * Wd + 7].c == 32 + tones[i] && front[(6 + hwPlot) * Wd + sw + 3].c == 56 + tones[i]);
    }
    setOption(0);
    paintGrid();
    CHECK(!thermalColors && front[2 * Wd + 7].c == 9 && front[(6 + hwPlot) * Wd + sw + 3].c == 56);
    setOption(6);
    beginThermalSample();
    observeZone(L"\\_TZ.GPUZ", 94.85);
    metricsUI();
    paintGrid();
    CHECK(thermalColors && temp < 0 && lead[0].tone == 0 && front[2 * Wd + 7].c == 9 &&
          front[(6 + hwPlot) * Wd + sw + 3].c == 56);
    memcpy(zonesACPI, saved, sizeof(saved));
    x270 = oldX270;
    knownZones = oldN;
    cpuZone = oldCpu;
    graphZone = oldGraph;
    temp = oldTemp;
    busy = oldBusy;
    prefs.style_g = oldMode;
    prefs.seconds_g = oldSpan;
    metricsUI();
    noticeEnd = 0;
    pageTo(1);
}
