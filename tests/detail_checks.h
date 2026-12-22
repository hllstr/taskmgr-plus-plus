// SPDX-License-Identifier: GPL-3.0-only
static void batteryProviderChecks(void) {
    if (!configManager() || !setupApi())
        return;
    GUID battery = {0x72631e54, 0x78a4, 0x11d0, {0xbc, 0xf7, 0, 0xaa, 0, 0xb7, 0xb3, 0x2a}};
    Pack saved[N(packs)];
    memcpy(saved, packs, sizeof(packs));
    int before = nb;
    nb = 0;
    if (presentBatteries(&battery)) {
        int countCM = nb;
        U full = 0, design = 0;
        each (i, nb) {
            full += packs[i].info.FullChargedCapacity;
            design += packs[i].info.DesignedCapacity;
        }
        nb = 0;
        setupBatteries(&battery);
        fprintf(report, "Battery providers CM=%d SetupAPI=%d\n", countCM, nb);
        each (i, nb) {
            full -= packs[i].info.FullChargedCapacity;
            design -= packs[i].info.DesignedCapacity;
        }
        CHECK(countCM == nb);
        CHECK(!full && !design);
    }
    nb = before;
    memcpy(packs, saved, sizeof(packs));
}
static void thermalChecks(void) {
    batteryProviderChecks();
    CHECK(isX270(L"LENOVO", L"ThinkPad X270 W10DG"));
    CHECK(!isX270(L"LENOVO", L"ThinkPad X2700") && !isX270(L"Other", L"ThinkPad X270"));
    CHECK(cpuCandidate(L"\\_TZ.THM0", true) && !cpuCandidate(L"\\_TZ.THM0", false));
    CHECK(!cpuCandidate(L"\\_TZ.THM1", true) && !cpuCandidate(L"\\_TZ.GPUZ", false));
    CHECK(cpuCandidate(L"\\_TZ.CPUZ", false) && !cpuCandidate(L"\\_TZ.CPUZ1", false));
    CHECK(validGpuReading(2400, true, 451));
    CHECK(!validGpuReading(2100, true, 451) && !validGpuReading(2700, false, 451));
    CHECK(!validGpuReading(3000, true, 0) && !validGpuReading(3000, true, MAXDWORD));
    Zone previous[N(zonesACPI)];
    memcpy(previous, zonesACPI, sizeof(previous));
    int countBefore = knownZones, cpuBefore = cpuZone, graphBefore = graphZone;
    bool wasX270 = x270;
    double before = temp;
    fprintf(report, "Temperature live x270=%d zone=%d value=%.2f gpuMissing=%d\n", x270, cpuZone, temp,
            !wcscmp(gpuTemperature(), NA));
    if (x270 && knownZones && temp >= 0)
        CHECK(cpuZone >= 0 && graphZone == cpuZone && temp > 0 && cpuEstimate()[0] == L'~');
    x270 = true;
    knownZones = 0;
    cpuZone = -1;
    beginThermalSample();
    sensorValue(10, L"\\_TZ.THM1", 298);
    CHECK(cpuZone == -1 && !wcscmp(cpuEstimate(), NA));
    sensorValue(10, L"\\_TZ.THM0", 325);
    sensorValue(10, L"\\_TZ.GPUZ", 342);
    CHECK(cpuZone == 1 && graphZone == cpuZone && fabs(temp - 51.85) < 0.001);
    CHECK(!wcscmp(cpuEstimate(), L"~52 °C"));
    beginThermalSample();
    sensorValue(10, L"\\_TZ.THM1", 312);
    sensorValue(10, L"\\_TZ.THM0", 0);
    CHECK(temp < 0 && graphZone == cpuZone && !wcscmp(cpuEstimate(), NA));
    beginThermalSample();
    sensorValue(10, L"\\_TZ.thm0", 328);
    sensorValue(10, L"\\_TZ.THM1", 316);
    CHECK(knownZones == 3 && !wcscmp(cpuEstimate(), L"~55 °C"));
    CHECK(fabs(zonesACPI[cpuZone].low - 51.85) < 0.001 && fabs(zonesACPI[cpuZone].high - 54.85) < 0.001);
    beginThermalSample();
    sensorValue(10, L"\\_TZ.THM0", 499);
    CHECK(temp < 0 && !wcscmp(cpuEstimate(), NA));
    x270 = wasX270;
    knownZones = countBefore;
    cpuZone = cpuBefore;
    graphZone = graphBefore;
    temp = before;
    memcpy(zonesACPI, previous, sizeof(previous));
}
static int captureHardware(void) {
    pageTo(1);
    hit(50, false);
    U start = GetTickCount64(), prior = 0;
    int frames = 0;
    while (GetTickCount64() - start < 62000) {
        housekeeping();
        if (prior != lastMeasure) {
            prior = lastMeasure;
            frames++;
        }
        Sleep(30);
    }
    // No addresses, network aliases or process names in shareable previews.
    each (i, 7) {
        if (i == 4)
            continue;
        hit(50 + i, false);
        paintGrid();
        char file[48];
        snprintf(file, sizeof(file), "live-%d.bmp", i);
        snapshot(file);
    }
    FILE *thermalLog = fopen("live-thermal.log", "w");
    if (!thermalLog)
        return 2;
    fprintf(thermalLog, "frames=%d x270=%d zone=%d", frames, x270, cpuZone);
    if (cpuZone >= 0) {
        Zone *z = &zonesACPI[cpuZone];
        fprintf(thermalLog, " source=%ls current=%.2f min=%.2f max=%.2f", z->name, z->current, z->low,
                z->high);
    }
    fclose(thermalLog);
    return (frames >= 30 && havePerformance && busy >= 0 && ramTotal > 0) ? 0 : 1;
}
static void detailChecks(void) {
    pageTo(1);
    now = GetTickCount64();
    measure();
    metricsUI();
    paintGrid();
    CHECK(havePerformance && perfinfo.PageSize > 0);
    thermalChecks();
    each (i, 8) {
        hit(50 + i, false);
        paintGrid();
        CHECK(desk.detail_g == i && hwCount > 0 && hwVisible > 0 && *lead[0].key);
        CHECK(hwVisible + hwPlot + 7 == Ht - 2 && hwOffset == 0);
        if (cpuZone >= 0 && (i == 0 || i == 6)) {
            int slot = i == 0 ? 2 : 0;
            CHECK(!wcscmp(lead[slot].value, cpuEstimate()) && wcsstr(lead[slot].key, L"ACPI"));
        }
        if (i == 6) {
            each (r, hwCount)
                CHECK(!wcsstr(hwRows[r].side[0].key, L"Fan") && !wcsstr(hwRows[r].side[1].key, L"Fan"));
        }
        CHECK(hitAt(sw + 2, 3) == 49);
        bool found[8] = {0};
        for (int j = sw; j < Wd; j++) {
            int id = hitAt(j, 3);
            if (id >= 50 && id <= 57)
                found[id - 50] = true;
        }
        CHECK(found[0] && found[1] && found[2] && found[3] && found[4] && found[5] && found[6] && found[7]);
        if (i == 4) {
            // Documentation-only addresses. Never save the machine's IP addresses to a preview.
            each (j, na) {
                localIP[j].luid = netDetail[j].luid;
                copy(localIP[j].ip4, L"192.0.2.42");
                copy(localIP[j].ip6, L"2001:db8::42");
            }
            paintGrid();
        }
        char filename[48];
        snprintf(filename, sizeof(filename), "detail-%d.bmp", i);
        snapshot(filename);
        fprintf(report, "Detail page=%d rows=%d visible=%d\n", i, hwCount, hwVisible);
        inputKey(VK_END);
        paintGrid();
        CHECK(hwOffset == hwMax());
        inputKey(VK_F5);
        CHECK(!nextInfo[i] && !nextGpuTemp);
        nextInfo[i] = nextGpuTemp = now + 60000;
        action(A_RELOAD);
        CHECK(!nextInfo[i] && !nextGpuTemp);
        nextInfo[i] = nextGpuTemp = now + 60000;
        hit(14, false);
        CHECK(!nextInfo[i] && !nextGpuTemp);
        paintGrid();
        CHECK(nextInfo[i] > now);
        inputKey(VK_HOME);
        paintGrid();
        CHECK(hwOffset == 0);
        inputKey(VK_RIGHT);
        paintGrid();
        CHECK(desk.detail_g == (i + 1) % 8);
        inputKey(VK_LEFT);
        paintGrid();
        CHECK(desk.detail_g == i);
        inputKey(VK_ESCAPE);
        paintGrid();
        CHECK(desk.detail_g == -1);
    }
    int w = Wd, h = Ht;
    Wd = 74;
    Ht = 17;
    each (i, 8) {
        hit(50 + i, false);
        paintGrid();
        CHECK(sw == 4 && hwVisible > 0 && hwCount > 0);
        CHECK(hitAt(7, 3) == 49);
        inputKey(VK_NEXT);
        paintGrid();
        CHECK(hwOffset == min(hwMax(), hwVisible));
        inputKey(VK_END);
        paintGrid();
        CHECK(hwOffset == hwMax());
        if (hwMax()) {
            CHECK(hitAt(Wd - 1, hwPlot + 7) == 10);
            procedure(win, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
            paintGrid();
            CHECK(hwOffset == max(0, hwMax() - 3));
            hwScrollTo(Ht - 3);
            paintGrid();
            CHECK(hwOffset == hwMax());
        }
        inputKey(VK_HOME);
        paintGrid();
        CHECK(hwOffset == 0);
    }
    int oldBatteries = nb;
    nb = 0;
    hit(55, false);
    paintGrid();
    CHECK(hwCount == 2 && !wcscmp(hwRows[1].side[0].value, L"No battery pack reported"));
    nb = oldBatteries;
    Wd = w;
    Ht = h;
    hit(49, false);
    paintGrid();
    CHECK(desk.detail_g == -1);
    DiskRaw a = {10000, 5, 2, 3, 0, 31}, b = {90000, 9, 3, 6, 2, 31};
    DiskDetail saved = drives[0];
    diskCounters(0, &a, &b, 10000000, 2, true);
    CHECK(fabs(drives[0].latency - 2) < .000001 && drives[0].queue == 2 && drives[0].iopsR == .5 &&
          drives[0].iopsW == 1.5);
    drives[0].latency = -1;
    diskCounters(0, &b, &b, 10000000, 2, true);
    CHECK(drives[0].latency < 0);
    drives[0] = saved;
    CHECK(diskIndex(L"_Total") == ALL_DISKS && diskIndex(L"0 C:") == 0 && diskIndex(L"999") == -1);
}
