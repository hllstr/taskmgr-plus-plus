// SPDX-License-Identifier: GPL-3.0-only
// No OS mutations. Use isolated records for every transition.
static void coreChecks(void) {
    {
        BYTE smbios[52] = {[4] = 44, [8] = 16, [9] = 6, [10] = 3, [13] = 3, [16] = 17, [17] = 34,
                           [20] = 3, [28] = 1, [30] = 13, [34] = 26, [48] = 0x60, [49] = 9};
        FirmwareFacts_g facts = decode_smbios((sl_u8){smbios, sizeof(smbios)}, 8192);
        CHECK(facts.installed_g == 8192 && facts.used_g == 1 && facts.speed_g == 2400 && !facts.unknown_g);
        CHECK(decode_smbios((sl_u8){smbios, 7}, 0).unknown_g && decode_smbios((sl_u8){smbios, 51}, 0).unknown_g);
        smbios[51] = 1;
        CHECK(decode_smbios((sl_u8){smbios, 52}, 0).unknown_g && !decode_smbios((sl_u8){smbios, 52}, 0).used_g);
        RawIds ids[15] = {0};
        sl_CounterIds_g keys = SLICE(CounterIds, ids, N(ids));
        const W dict[] = L"7\0GPU Engine\0" L"7\0gpu engine\0" L"12\0% Idle Time\0";
        CHECK(counter_dictionary((sl_u16){(gs_u16 *)dict, N(dict)}, keys) &&
              ids[0].count == 1 && ids[R_QUIET].id[0] == 12 && ids[R_BASE].id[0] == 12);
        CHECK(!counter_dictionary((sl_u16){(gs_u16 *)dict, 9}, keys));
        CHECK(!counter_dictionary(wideSpan(L"4294967295"), keys));
        W queryBuf[32];
        each (i, N(ids)) ids[i] = (RawIds){{i + 1}, 1};
        CHECK(counter_query(keys, true, (sl_u16){(gs_u16 *)queryBuf, N(queryBuf)}) && !wcscmp(queryBuf, L"1 2 3 4 5"));
        CHECK(!counter_query(keys, false, (sl_u16){(gs_u16 *)queryBuf, 7}));
    }
    if (!ownedSession) {
        Process order[2] = {{.pid = 400, .start = 7, .key = 41}, {.pid = 401, .start = 9, .key = 42}};
        Rates sample[2];
        detachTraffic(order, 2, sample);
        pendingIO[1].io = 200;
        pendingIO[1].net = 90;
        order[0] = order[1];
        detachTraffic(order, 1, sample);
        pendingIO[0].io += 25;
        CHECK(sample[0].net == 90 && sample[0].io + pendingIO[0].io == 225);
        roll_traffic(SLICE(Sample, order, 1), SLICE(Traffic, sample, 1), 2000, 1000);
        CHECK(sample[0].diskRate == 200 && pendingIO[0].io == 25);
        detachTraffic(order, 1, sample);
        CHECK(sample[0].io == 25 && !pendingIO[0].io);
        pendingIO[0].io = 900;
        order[0].start++;
        detachTraffic(order, 1, sample);
        CHECK(!sample[0].io && !sample[0].key);
        detachTraffic(order, 0, sample);
    }
    {
        CHECK(theme_color(wideSpan(L"fFa101"), 0) == RGB(255, 161, 1));
        CHECK(theme_color(wideSpan(L"fffff!"), 0x123456) == RGB(18, 52, 86));
        CHECK(theme_color(wideSpan(L"fffff"), 0xffffffff) == CLR_INVALID);
        CHECK(usable_theme(wideSpan(L"Carbon Classic")) && !usable_theme(wideSpan(L"../escape")));
        CHECK(theme_stem(wideSpan(L"dark.2.ini"), 7) == 6 && !theme_stem(wideSpan(L"dark.2.ini"), 6));
        CHECK(!theme_stem(wideSpan(L".ini"), 128) && !theme_stem(wideSpan(L"none"), 128));
        CHECK(theme_source(-1, false).reset_g && theme_source(-1, true).preset_g == 1);
        CHECK(theme_source(2, false).preset_g == 2 && !theme_source(2, false).reset_g);
        GpuReading_g reading = gpu_observation(2400, true, 551);
        CHECK(reading.valid_g && reading.delay_g == 2000 && !wcscmp((W *)reading.display_g.units_g.e, L"55.1 °C"));
        CHECK(gpu_observation(2400, true, 0).delay_g == 10000 && gpu_observation(2399, true, 550).delay_g == 60000);
        CHECK(!gpu_observation(2500, false, 550).valid_g && gpu_observation(2500, true, 1500).valid_g);
        PagePlan_g plan = table_plan(0, 0, 134, 1024, true);
        CHECK(plan.grouped_g && !plan.filter_g && plan.capacity_g == 201);
        CHECK(!table_plan(0, 1, 134, 1024, true).grouped_g && table_plan(5, 0, 134, 1024, false).details_g);
        CHECK(table_plan(6, 0, 134, 1024, true).filter_g && table_plan(0, 0, 800, 1024, false).capacity_g == 1024);
        CHECK(retained_rows(1, 130, 768) == 256 && retained_rows(385, 130, 768) == 512);
        CHECK(retained_rows(1, 130, 256) == 256 && retained_rows(730, 130, 768) == 768);
        Words_g filter = log_query(1, 1);
        CHECK(!wcscmp((W *)filter.units_g.e, L"*[System[Level<=2 and TimeCreated[timediff(@SystemTime) <= 3600000]]]"));
        filter = log_query(2, 0);
        CHECK(!wcscmp((W *)filter.units_g.e, L"*[System[Level=3]]"));
        W line[64];
        sl_u16 out = {(gs_u16 *)line, N(line)}, progress = wideSpan(L"Waiting"), msg = wideSpan(L"Saved");
        CHECK(transient_status(out, true, false, 4, 5, progress, msg, wideSpan(L"x"), 10) && !wcscmp(line, L"Waiting"));
        CHECK(transient_status(out, true, true, 4, 5, progress, msg, wideSpan(L"x"), 10) && !wcscmp(line, L"Saved"));
        CHECK(transient_status(out, false, false, 5, 5, progress, msg, wideSpan(L"x"), 10) &&
              !wcscmp(line, L"Filter  x    /    10 rows    Esc  Clear"));
        CHECK(!transient_status(out, false, false, 5, 5, progress, msg, wideSpan(L""), 10));
    }
    {
        ServicePoll_g s = poll_service(50, 5000, false, true);
        CHECK(s.action_g.tag == ServiceAction_g_Wait_g_k && s.next_g == 150);
        CHECK(poll_service(4991, 5000, false, true).next_g == 5000);
        CHECK(poll_service(5000, 5000, false, true).action_g.tag == ServiceAction_g_Timeout_g_k);
        CHECK(poll_service(5001, 5000, true, false).action_g.tag == ServiceAction_g_Start_g_k);
        CHECK(poll_service(120, 5000, false, false).action_g.tag == ServiceAction_g_Timeout_g_k);
        CHECK(service_wakeup(100, 500, true, 130) == 30 && service_wakeup(100, 10, true, 130) == 10);
        CounterStep_g first = counter_start(true, true, true);
        CHECK(first.tag == CounterStep_g_Perflib_g_k);
        CHECK(counter_next(first, true).tag == CounterStep_g_Publish_g_k);
        CounterStep_g fallback = counter_next(first, false);
        CHECK(fallback.tag == CounterStep_g_Baseline_g_k);
        CHECK(counter_next(fallback, true).tag == CounterStep_g_Skip_g_k);
        CHECK(counter_next(fallback, false).tag == CounterStep_g_Switch_g_k);
        CHECK(counter_start(true, true, false).tag == CounterStep_g_Switch_g_k);
        CHECK(sensor_interval(100, 20, 3, 4, 0, 0).seconds_g == 0);
        CHECK(sensor_interval(100, 150, 3, 4, 10, 50).seconds_g == 0);
        CHECK(sensor_interval(100, 150, 3, 8, 10, 10).seconds_g == 0.5);
    }
    {
        CounterPlan_g cpuPlan = counter_plan(R_CPU, wideSpan(L"0,1"), ALL_DISKS);
        CounterPlan_g mhzPlan = counter_plan(R_CPU, wideSpan(L"_Total"), ALL_DISKS);
        CHECK(cpuPlan.pair_g && cpuPlan.source_g.tag == CounterSource_g_Core_g_k);
        CHECK(!mhzPlan.pair_g && mhzPlan.source_g.tag == CounterSource_g_Frequency_g_k);
        gs_u64 a[] = {50, 2, 30, 50}, b[] = {60, 2400, 40, 80};
        Interval_g period = {100, 2};
        Reading_g raw = raw_reading(cpuPlan.source_g, (sl_u64){0}, KEYS(b, 4), period);
        CHECK(raw.tag == Reading_g_Missing_g_k && raw.u.v_Missing_g.reason_g.tag == Gap_g_NoBaseline_g_k);
        raw = raw_reading(mhzPlan.source_g, (sl_u64){0}, KEYS(b, 4), period);
        CHECK(raw.tag == Reading_g_Frequency_g_k && raw.u.v_Frequency_g.mhz_g == 2400);
        raw = raw_reading(cpuPlan.source_g, KEYS(a, 4), KEYS(b, 4), period);
        CHECK(raw.tag == Reading_g_Core_g_k && raw.u.v_Core_g.busy_g == 90);
        raw = raw_reading(cpuPlan.source_g, KEYS(b, 4), KEYS(a, 4), period);
        CHECK(raw.tag == Reading_g_Missing_g_k && raw.u.v_Missing_g.reason_g.tag == Gap_g_Reset_g_k);
        CHECK(raw_reading(cpuPlan.source_g, KEYS(a, 4), KEYS(b, 1), period).tag == Reading_g_Missing_g_k);
        CHECK(formatted_reading(10, 0).tag == Reading_g_Missing_g_k);
        CHECK(formatted_reading(10, 320).tag == Reading_g_Temperature_g_k);
        CHECK(formatted_reading(42, 1).tag == Reading_g_Missing_g_k);
    }
    {
        BufferSpan_g spans[] = {{4097, 8191, MEM_ROWS}, {0, 4096, MEM_CELLS}};
        PageOwner_g slots[5] = {{0}, {0}, {0}, {MEM_OTHER, true}, {0}};
        U addresses[5] = {4096, 8192, 16384, 8192, UINT64_MAX};
        classify_pages(SLICE(PageOwner, slots, 5), KEYS(addresses, 5), SLICE(BufferSpan, spans, 2),
                       4096, 16384, 20480, false);
        CHECK(slots[0].index_g == 255 && slots[1].index_g == MEM_ROWS);
        CHECK(slots[2].index_g == MEM_STACK && slots[3].index_g == MEM_OTHER && slots[4].index_g == 255);
        classify_pages(SLICE(PageOwner, slots, 5), KEYS(addresses, 5), SLICE(BufferSpan, spans, 2),
                       4096, 16384, 20480, true);
        CHECK(slots[3].index_g == MEM_ROWS && slots[3].shared_g);
        CHECK(memory_usage(0, 0).percent_g < 0 && memory_usage(100, 101).used_g < 0);
        CHECK(memory_usage(1024, 256).percent_g == 75.0);
        LinkSample_g packet = {5, 2000, 250, 325, 1, 2, 4, 8, 1, 1, 2, 2};
        LinkRates_g link = link_rates(packet, 5, 1000, 125, 25);
        CHECK(link.rx_g == 125 && link.tx_g == 300 && link.errors_g == 3);
        CHECK(link.drops_g == 12 && link.packets_g == 6);
        CHECK(link_rates(packet, 4, 1000, 125, 25).rx_g == -1);
        CHECK(link_rates(packet, 5, 1000, 251, 25).rx_g == -1);
        CHECK(report_offset(20, 17, 7, 9) == 8 && report_offset(20, 17, 7, -9) == 0);
        Sample_g a[2] = {{.pid_g = 50, .start_g = 30}, {.pid_g = 51, .start_g = 40, .ppid_g = 50}};
        Target_g out[2] = {{0}};
        sl_Sample_g input = SLICE(Sample, a, 2);
        sl_Target_g result = SLICE(Target, out, 2);
        CHECK(!expand_targets(input, 0, result));
        out[0].pid_g = 50;
        out[0].birth_g = 30;
        out[0].state_g = T_PROTECTED;
        CHECK(!expand_targets(input, 0, result));
        out[0].state_g = T_READY;
        CHECK(expand_targets(input, 0, result) == 2 && out[1].pid_g == 51 && out[1].birth_g == 40);
        CHECK(!trim_scope(A_REDUCE_ONE, a, false, (sl_u64){0}, (sl_Identity_g){0}));
        CHECK(!trim_scope(-1, a, true, (sl_u64){0}, (sl_Identity_g){0}));
    }
    {
        Sample_g samples[3] = {{.gpu_g = 1.25, .priv_g = true}, {.gpu_g = -1}, {.gpu_g = 60.0}};
        sl_Sample_g span = SLICE(Sample, samples, 3);
        begin_gpu(span, true, true);
        CHECK(samples[0].priv_g && samples[0].gpu_g == -1 && samples[0].priorGpu_g == 1.25);
        samples[0].gpu_g = 21.25;
        samples[1].gpu_g = 82;
        samples[2].gpu_g = 79.99;
        finish_gpu(span, 700);
        CHECK(samples[0].burstUntil_g == 2700 && !samples[1].burstUntil_g && !samples[2].burstUntil_g);
        begin_gpu(span, false, false);
        CHECK(!samples[0].priv_g && samples[0].priorGpu_g == -1);
        samples[2].gpu_g = 100;
        finish_gpu(span, 900);
        CHECK(!samples[2].burstUntil_g);
        begin_gpu((sl_Sample_g){0}, true, true);
        finish_gpu((sl_Sample_g){0}, 1000);
    }
    {
        Sample_g list[2] = {{.pid_g = 12, .start_g = 50, .key_g = 120}, {.pid_g = 13, .start_g = 51, .key_g = 130}};
        Identity_g ids[3] = {{12, 0, 49}, {12, 0, 50}, {13, 0, 51}};
        U marked[2] = {130};
        Marked_g result = mark_members(SLICE(Sample, list, 2), SLICE(Identity, ids, 3), KEYS(marked, 2), 1);
        CHECK(result.count_g == 2 && result.matched_g == 2 && result.skipped_g == 1);
        CHECK(marked[0] == 130 && marked[1] == 120);
        result = mark_members(SLICE(Sample, list, 2), SLICE(Identity, ids, 3), KEYS(marked, 1), 1);
        CHECK(result.count_g == 1 && result.matched_g == 1 && result.skipped_g == 2);
        Record_g table[2] = {{.pid_g = 12}, {.pid_g = 13}};
        int order[5] = {-101, -1, 2, 1, 0};
        CHECK(locate_process(SLICE(Record, table, 2), INTS(order, 5), 12) == 4);
        CHECK(locate_process(SLICE(Record, table, 2), INTS(order, 5), 14) == -1);
        int sizes[] = {7, 8, 9};
        Decorated_g cell = special_row(-2, 0, 0, 0, 0, (sl_Departed_g){0}, INTS(sizes, 3), 2, false);
        CHECK(!wcscmp((const W *)cell.label_g.units_g.e, L"› Background processes (8)"));
    }
    {
        int differences = 0;
        sl_u8 suffix = {(uint8_t *)" MB", 3};
        each (places, 3) {
            double scale = places == 2 ? 100 : places == 1 ? 10 : 1;
            each (i, 1024) {
                double middle = (i + .5) / scale;
                double cases[] = {i / scale, middle, nextafter(middle, 0), nextafter(middle, INFINITY),
                                  i * 123456.6789 + .989, i * .000013, 999999999999.999};
                each (j, N(cases)) {
                    Words_g ref = native_decimal(cases[j], places, false, suffix);
                    Words_g test = display_number(cases[j], places, suffix);
                    differences += wcscmp((const W *)ref.units_g.e, (const W *)test.units_g.e) != 0;
                }
            }
        }
        fprintf(report, "Numeric comparisons=21504 differences=%d\n", differences);
        CHECK(differences == 0);
    }
    {
        U keys[2] = {0};
        int n = toggle_key(KEYS(keys, 2), 0, 123);
        n = toggle_key(KEYS(keys, 2), n, 456);
        CHECK(toggle_key(KEYS(keys, 2), n, 789) == 2 && keys[1] == 456);
        CHECK(toggle_key(KEYS(keys, 2), n, 123) == 1 && keys[0] == 456);
        W input[4] = {0};
        sl_u16 dst = {(gs_u16 *)input, N(input)};
        CHECK(!type_unit(dst, SEARCH, '/') && !type_unit(dst, PROPERTIES, 'x'));
        CHECK(type_unit(dst, RUN, 'x') && type_unit(dst, RUN, 0xd83d) && type_unit(dst, RUN, 0xde80));
        CHECK(!type_unit(dst, RUN, 'y'));
        erase_entry(dst);
        CHECK(!wcscmp(input, L"x"));
        paste_entry(dst, wideSpan(L"ab\r\ncd"));
        CHECK(!wcscmp(input, L"ab"));
        paste_entry(dst, wideSpan(L"ab\U0001f680"));
        CHECK(!wcscmp(input, L"ab"));
        CHECK(text_append(dst, 3, wideSpan(L"x")) == -1 && input[0] == 'a');
        CHECK(text_append(dst, 1, wideSpan(L"cd")) == 4 && !wcscmp(input, L"acd"));
        CHECK(text_capacity(4090, 10, TEXT_UNITS) == 8192);
        CHECK(text_capacity(TEXT_UNITS, 1, TEXT_UNITS) == 0);
        CHECK(text_retained(3000, 32768) == 4096 && text_retained(11000, 16384) == 16384);
        W time[64];
        lifetime(time, N(time), 86399);
        CHECK(!wcscmp(time, L"23:59:59"));
        lifetime(time, N(time), 86401);
        CHECK(!wcscmp(time, L"1d 00:00:01"));
        int saved = used;
        W block[1024];
        each (i, N(block)) block[i] = 'Z';
        block[N(block) - 1] = 0;
        W *base = arena;
        each (i, 48) { if (put(block) != saved + 1024 * i) break; }
        CHECK(base == arena && used == saved + 48 * 1024);
        int high = capacity;
        used = saved;
        trimText();
        CHECK(capacity < high && capacity >= used && !arena[0]);
    }
    {
        CHECK(sample_thermal(true, 0, 5000, 5000, true));
        CHECK(!sample_thermal(true, 0, 4000, 5000, true));
        CHECK(sample_thermal(true, 8, 4000, 5000, true));
        CHECK(valid_pack(1234, 0) && !valid_pack(0, 0));
        CHECK(!valid_pack(UINT32_MAX, 100) && !valid_pack(100, UINT32_MAX));
        CHECK(cpu_interval(150, 75, 100, 60, -1).usage_g == 70.);
        CHECK(cpu_interval(99, 75, 100, 60, -1).elapsed_g == 0);
        CHECK(cpu_interval(150, 59, 100, 60, -1).elapsed_g == 0);
        CHECK(diskIndex(L"1abc") == -1 && diskIndex(L"42949672960 C:") == -1);
        CHECK(diskIndex(L"_TOTAL") == ALL_DISKS && diskIndex(L"17") == 17);
        double cpu[2] = {-1, -1};
        core_reading((sl_f64){cpu, 2}, wideSpan(L"0,1"), 110);
        core_reading((sl_f64){cpu, 2}, wideSpan(L"0,_Total"), 5);
        CHECK(cpu[0] == -1 && cpu[1] == 100);
        Sample_g sample = {.pid_g = 777, .gpu_g = -1};
        double load[3] = {0};
        EngineName_g labels[3] = {0};
        sl_Sample_g samples = {&sample, 1};
        const W *id = L"pid_777_luid_0x1234_phys_0_eng_2_engtype_VideoDecodeExtraLong";
        double v = gpu_reading(samples, (sl_f64){load, 3}, SLICE(EngineName, labels, 3), -1, wideSpan(id), 80);
        CHECK(sample.gpu_g == 80 && v == 80 && load[2] == 80);
        CHECK(!wcscmp((const W *)sample.engine_g.e, L"GPU 0 - VideoDecodeE"));
        CHECK(!wcscmp((const W *)labels[2].units_g.e, L"VideoDecodeExtraLong"));
        v = gpu_reading(samples, (sl_f64){load, 3}, SLICE(EngineName, labels, 3), v, wideSpan(id), 40);
        CHECK(sample.gpu_g == 80 && v == 100 && load[2] == 120);
        gpu_reading(samples, (sl_f64){load, 3}, SLICE(EngineName, labels, 3), v,
                    wideSpan(L"pid_4294968073_eng_-1"), 95);
        CHECK(sample.gpu_g == 80 && load[0] == 0);
        reset_engines((sl_f64){load, 3}, SLICE(EngineName, labels, 3));
        CHECK(!load[2] && !labels[2].units_g.e[0] && sample.gpu_g == 80);
        legacy_private(samples, 777, 67108864., true, 700);
        CHECK(sample.priv_g && sample.burstUntil_g == 2700);
        legacy_private(samples, 777, -1, false, 900);
        CHECK(sample.mem_g == 67108864.);
    }
    {
        CommandContext_g c = {.process_g = true, .confirmed_g = A_RESTART};
        CHECK(command_request(A_FORCE, c).kind_g.tag == Operation_g_End_g_k);
        c.process_pid_g = 77;
        c.row_pid_g = 42;
        CHECK(command_request(A_DETAILS, c).kind_g.u.v_Jump_g.pid_g == 77);
        c.page_g = 7;
        CHECK(command_request(A_DETAILS, c).kind_g.u.v_Jump_g.pid_g == 42);
        CHECK(command_request(A_PATH, c).verify_g && !command_request(A_PID, c).verify_g);
        CHECK(command_request(304, c).kind_g.u.v_SetClass_g.index_g == 4);
        CHECK(command_request(A_ADMIN, c).kind_g.tag == Operation_g_ConfirmAdmin_g_k);
        CHECK(command_request(800 + A_ADMIN, c).kind_g.tag == Operation_g_Reject_g_k);
        CHECK(command_request(800 + A_RESTART, c).verify_g);
        CHECK(command_request(320, c).kind_g.tag == Operation_g_Ignore_g_k);
        CHECK(command_request(398, c).kind_g.tag == Operation_g_Ignore_g_k);
        CHECK(command_request(399, c).kind_g.tag == Operation_g_SetMask_g_k);
        CHECK(command_request(463, c).kind_g.tag == Operation_g_SetMask_g_k);
        CHECK(command_request(464, c).kind_g.tag == Operation_g_Ignore_g_k);
        CHECK(!affinity_change(400, 1, 3) && !affinity_change(403, 1, 3));
        CHECK(affinity_change(463, 1, UINT64_MAX) == (1ULL << 63 | 1ULL));
        CHECK(affinity_change(399, 1, 3) == 3);
        CHECK(service_plan(A_SERVICE_RESTART).wait_g && !service_plan(A_SERVICE_START).stop_g);
        CHECK(restart_state(false, 16, 15).tag == Restart_g_Cancel_g_k);
        CHECK(restart_state(true, 16, 15).tag == Restart_g_Launch_g_k);
        CHECK(!same_review(true, true, 10, 11) && same_review(true, true, 10, 10));
        Identity_g output[1];
        W reviewData[] = L"--review-close 4294967295:18446744073709551615";
        ReviewList_g parsed = parse_review((sl_u16){(gs_u16 *)reviewData, N(reviewData)-1},
                                           (sl_Identity_g){output, 1});
        CHECK(parsed.kind_g == A_CLOSE && parsed.count_g == 1 && output[0].birth_g == UINT64_MAX);
        CHECK(!parse_review((sl_u16){(gs_u16 *)reviewData, N(reviewData)-1},
                            (sl_Identity_g){NULL, 0}).count_g);
    }
    {
        // Typed UI transitions and storage boundaries. No live actions or clipboard.
        Screen_g screen = {.page_g = 0, .selected_g = 123, .cursor_g = 4, .first_g = 1, .hold_g = 99};
        HitContext_g input = {.count_g = 10, .pages_g = PAGE_COUNT, .columns_g = 10, .visible_g = 8};
        Dispatch_g hitMem = route_hit(screen, 73, input);
        CHECK(hitMem.route_g.tag == Route_g_Regroup_g_k && hitMem.state_g.column_g == 3);
        CHECK(hitMem.state_g.descending_g && !hitMem.state_g.selected_g && !hitMem.state_g.hold_g);
        CHECK(route_hit(hitMem.state_g, 70, input).route_g.tag == Route_g_Regroup_g_k);
        CHECK(route_hit(screen, 5, input).route_g.tag == Route_g_Frozen_g_k);
        CHECK(route_hit(screen, 1010, input).route_g.tag == Route_g_Ignore_g_k);
        input.popup_g = true;
        CHECK(route_hit(screen, 73, input).route_g.tag == Route_g_Dismiss_g_k);
        Route_g pick = route_hit(screen, 30009, input).route_g;
        CHECK(pick.tag == Route_g_Pick_g_k && pick.u.v_Pick_g.index_g == 9);
        input.popup_g = false;
        CHECK(route_hit(screen, 49, input).route_g.tag == Route_g_Overview_g_k);
        Navigation_g nav = {.pages_g = PAGE_COUNT};
        Route_g close = route_key(screen, VK_F9, false, false, nav, input).route_g;
        CHECK(close.tag == Route_g_End_g_k && close.u.v_End_g.mode_g.tag == EndMode_g_RequestClose_g_k);
        Route_g force = route_key(screen, VK_F9, false, true, nav, input).route_g;
        CHECK(force.tag == Route_g_End_g_k && force.u.v_End_g.mode_g.tag == EndMode_g_RequestForce_g_k);
        CHECK(switch_page(screen, -1, PAGE_COUNT).tag == PageChange_g_Invalid_g_k);
        CHECK(switch_page(screen, PAGE_COUNT, 999).tag == PageChange_g_Invalid_g_k);
        PageChange_g events = switch_page(screen, 9, PAGE_COUNT);
        CHECK(events.tag == PageChange_g_Open_g_k && events.u.v_Open_g.state_g.descending_g);
        PageChange_g about = switch_page(screen, ABOUT, PAGE_COUNT);
        CHECK(about.tag == PageChange_g_Open_g_k && about.u.v_Open_g.prepare_g.tag == OnEnter_g_Report_g_k);
        gs_u16 search[] = {'x', 0};
        TabLocal_g local = clear_tab((sl_u16){search, 2});
        CHECK(!search[0] && !local.marked_g && !local.event_offset_g && !local.notice_until_g);
        gs_u16 startupText[] = {0, 'a', 0, 'b', 0};
        Record_g registration = {.ref_g = 2};
        registration.text_g.e[0] = 1;
        registration.text_g.e[3] = 3;
        registration.val_g.e[1] = 1;
        CHECK(startup_change(3, SLICE(Record, &registration, 1), (sl_u16){startupText, 5}, 2, 1,
                             wideSpan(L"a"), wideSpan(L"b")).tag == StartupChange_g_Disable_g_k);
        CHECK(startup_change(3, SLICE(Record, &registration, 1), (sl_u16){startupText, 4}, 2, 1,
                             wideSpan(L"a"), wideSpan(L"b")).tag == StartupChange_g_Stale_g_k);
        CHECK(action_feedback(true, true, true).tag == Feedback_g_Protected_g_k);
        CHECK(service_window(100).deadline_g == 5100);
        CHECK(startup_state(2) == 1 && startup_state(3) == -1 && !startup_state(42));
        CHECK(!working_set(-1, 0) && !priority_class(INT_MAX) && !same_image(-1, 0));
        Record_g filter = {.pid_g = 12345};
        filter_rows(SLICE(Record, &filter, 1), 0, wideSpan(L"234"));
        CHECK(filter.show_g);
        filter_rows(SLICE(Record, &filter, 1), 0, wideSpan(L"23456"));
        CHECK(!filter.show_g);
        Screen_g moving = {.page_g = 0, .cursor_g = 9};
        gs_i32 indexes[] = {-1, 0};
        Record_g selectedRow = {.key_g = 123};
        position_screen(&moving, SLICE(Record, &selectedRow, 1), INTS(indexes, 2), 7, true);
        CHECK(moving.selected_g == 123 && moving.cursor_g == 1 && moving.top_g == 1);
        moving.cursor_g = 0;
        position_screen(&moving, SLICE(Record, &selectedRow, 1), INTS(indexes, 2), 7, true);
        CHECK(!moving.selected_g && !moving.top_g && view_height(INT_MIN) == 1);
        CHECK(view_index(INTS(indexes, 2), 2) == -100 && !release_hold(&moving));
        CHECK(!hold_expired(100, 101, true) && hold_expired(100, 100, false));
        CHECK(popup_choice(CONFIRM, 1, 800 + A_RESTART, A_ADMIN).tag == PopupChoice_g_Dismiss_g_k);
        CHECK(popup_choice(MENU, 1, 800 + A_ADMIN, A_ADMIN).tag == PopupChoice_g_Dismiss_g_k);
        CHECK(popup_choice(CONFIRM, 1, 800 + A_ADMIN, A_ADMIN).tag == PopupChoice_g_Confirmed_g_k);
        CHECK(dialog_exit(REDUCE_RUNNING).tag == DialogExit_g_StopReduction_g_k);
        CHECK(change_setting((Preferences_g){0}, 8, true).effect_g.tag == SettingEffect_g_StopTrace_g_k);
        CHECK(change_setting((Preferences_g){0}, 8, false).effect_g.tag == SettingEffect_g_StartTrace_g_k);
        gs_i32 badMap[] = {-1, 5, 0};
        CHECK(visible_option(INTS(badMap, 3), -1, 1) == -1 && visible_option(INTS(badMap, 3), 1, 1) == -1);
        CHECK(visible_option(INTS(badMap, 3), 2, 1) == 0 && visible_option(INTS(badMap, 3), INT_MAX, 1) == -1);
        gs_u16 pair[] = {'a', 0xd83d, 0xde00};
        gs_u16 shortQuery[3] = {0};
        Screen_g filtered = search_changed(screen, (sl_u16){shortQuery, 3}, (sl_u16){pair, 3});
        CHECK(!filtered.selected_g && filtered.refresh_g && shortQuery[0] == 'a' && !shortQuery[1]);
        CHECK(popup_choice(REDUCE_REVIEW, -1, 0, 0).tag == PopupChoice_g_Ignore_g_k);
        CHECK(popup_choice(TASK_REVIEW, 1, A_TASK_WAIT, 0).tag == PopupChoice_g_Task_g_k);
        Inspector_g summary = inspect_start();
        ReportChange_g view = inspect_view(STATISTICS, 18, summary);
        CHECK(view.view_g.mode_g.tag == ReportMode_g_Other_g_k && view.effect_g.tag == ReportEffect_g_Sample_g_k);
        CHECK(inspect_view(STATISTICS, 17, view.view_g).effect_g.tag == ReportEffect_g_Ignore_g_k);
        view = inspect_view(STATISTICS, 16, view.view_g);
        CHECK(view.view_g.mode_g.tag == ReportMode_g_Map_g_k);
        CHECK(inspect_view(ABOUT, 16, summary).effect_g.tag == ReportEffect_g_Ignore_g_k);
        CHECK(report_work(STATISTICS, view.view_g, 2000, 500, false).tag == ReportWork_g_Retain_g_k);
        CHECK(report_work(STATISTICS, summary, 2000, 500, false).tag == ReportWork_g_Capture_g_k);
        CHECK(report_work(ABOUT, summary, 0, 0, true).tag == ReportWork_g_About_g_k);
        CHECK(report_work(-1, summary, 0, 0, true).tag == ReportWork_g_Retain_g_k);
        gs_u32 cells[12] = {0};
        sl_u32 canvas = {cells + 1, 10};
        clear_cells(canvas, 5, -2, -1, 10, 4, 2);
        CHECK(!cells[0] && !cells[11] && cells[1] == 0x20020 && cells[10] == 0x20020);
        W lineInput[] = L"X\tYZ12";
        text_cells(canvas, 5, -1, 0, 5, 8, (sl_u16){(gs_u16 *)lineInput, 6});
        CHECK(cells[1] == 0x80020 && cells[2] == 0x80059 && cells[4] == 0x82026 && !cells[0]);
        ModuleBytes_g item = {.priv_g = 2048, .shareable_g = 1024};
        item.name_g.e[0] = 0x03a9;
        ResidentBytes_g reportBytes = {.valid_g = true, .priv_g = 2048, .total_g = 3072, .shareable_g = 1024};
        HeapBreakdown_g heap = {0};
        W copied[256] = L"unchanged";
        CHECK(!serialize_report((sl_u16){(gs_u16 *)copied, 2}, &reportBytes, &heap, (sl_ModuleBytes_g){&item, 1},
                                nativeText(APP_VERSION), false, false, true));
        CHECK(!wcscmp(copied, L"unchanged"));
        CHECK(serialize_report((sl_u16){(gs_u16 *)copied, N(copied)}, &reportBytes, &heap,
                               (sl_ModuleBytes_g){&item, 1}, nativeText(APP_VERSION), false, false, true));
        CHECK(wcsstr(copied, L"\u03a9\t2\t1\t3\r\n"));
        CHECK(!serialize_report((sl_u16){(gs_u16 *)copied, N(copied)}, &reportBytes, &heap,
                                (sl_ModuleBytes_g){NULL, 0}, nativeText(APP_VERSION), false, true, false));
    }
    Sample_g samples[3] = {{.pid_g = 301, .start_g = 170}, {.pid_g = 777, .start_g = 180},
                           {.pid_g = 404, .start_g = 190}};
    sl_Sample_g snapshot = {samples, 3};
    Totals_g totals[1] = {0};
    sl_Totals_g history = {totals, 1};
    Sample_g *p = samples;
    U expected = (170 ^ (301ULL * 0x9e3779b97f4a7c15ULL)) | 1;
    CHECK(process_key(301, 170) == expected);
    first_sample(p, expected, 30, 2, true, false);
    CHECK(p->fresh_g && p->group_g == 1 && p->arrivedUntil_g == 3030);
    CHECK(by_pid(snapshot, 301) == 0 && by_key(snapshot, expected) == 0);
    CHECK(by_pid(snapshot, 999) == -1 && by_key(snapshot, 999) == -1);
    CHECK(replaced(300, 301, true, false));
    CHECK(!replaced(300, 300, true, false));
    CHECK(replaced(300, 0, true, true) && replaced(0, 0, false, false));
    CHECK(!replaced(300, 0, true, false));
    CHECK(inventory_merge(false, true, 0, 1, false, false).tag == Merge_g_Full_g_k);
    CHECK(inventory_merge(true, true, 40, 41, true, false).tag == Merge_g_Replace_g_k);
    CHECK(inventory_merge(true, false, 40, 40, true, false).tag == Merge_g_Keep_g_k);
    CHECK(verify_birth(100, 120).tag == BirthCheck_g_Conflict_g_k);
    CHECK(verify_birth(100, 0).u.v_Accept_g.start_g == 100);
    Observation_g sample = {11, 4, 170, 400, 20, 52, 12, true};
    observe_process(p, sample, 40, 4, true);
    CHECK(p->ppid_g == 11 && p->threads_g == 4 && p->active_g == 4 && p->priv_g);
    CHECK(p->mem_g == 400 && p->capturedAt_g == 40 && p->capturedTime_g == 20);
    CHECK(sample_source(p, true, 40).tag == SampleSource_g_Skip_g_k);
    Sample_g windows[2] = {{.pid_g = 31, .active_g = 5}, {.pid_g = 32, .active_g = 4}};
    sl_Sample_g snapRows = {windows, 2};
    CHECK(attach_window(snapRows, 32, true) == 1 && windows[1].hung_g && windows[1].visible_g);
    CHECK(attach_window(snapRows, 32, false) == -1 && attach_window(snapRows, 0, true) == -1);
    CHECK(stale_sample(snapRows, 2, 5, true) == 1 && stale_sample(snapRows, 2, 5, false) == -1);
    p->accessible_g = 1;
    CHECK(sample_source(p, true, 40).tag == SampleSource_g_Captured_g_k);
    CHECK(sample_source(p, false, 40).tag == SampleSource_g_Query_g_k);
    p->accessible_g = 0;
    sample.birth_g++;
    sample.physical_g += 67108864;
    observe_process(p, sample, 50, 5, true);
    CHECK(p->capturedAt_g == 0 && p->burstUntil_g == 2050);
    clear_pulses(snapshot);
    CHECK(!p->arrivedUntil_g && !p->burstUntil_g);
    account(p, history, 100, 200, 1000, true, true, 1000, 1400);
    CHECK(p->cpu_g == -1 && p->read_g == -1 && p->write_g == -1 && !p->fresh_g);
    account(p, history, 125, 100, 1250, true, true, 1250, 1450);
    CHECK(p->cpu_g == 25 && p->read_g == 1000 && p->write_g == 200);
    CHECK(totals->ticks_g == 25 && totals->rd_g == 250 && totals->wr_g == 50);
    account(p, history, 175, 100, 1500, true, false, 0, 0);
    CHECK(p->cpu_g == 50 && p->burstUntil_g == 3500 && p->rb_g == 1250 && p->wb_g == 1450);
    account(p, history, 180, 100, 1750, true, true, 1, 1);
    CHECK(p->read_g == -1 && p->write_g == -1 && totals->rd_g == 250);
    {
        Sample_g isolated = {.history_g = INT_MAX, .fresh_g = true};
        account(&isolated, history, 20, 40, 1000, false, true, 1000, 2000);
        account(&isolated, history, 40, 40, 1250, false, false, 0, 0);
        CHECK(isolated.ioAt_g == 1000 && isolated.read_g == -1 && isolated.write_g == -1);
        account(&isolated, history, 60, 40, 1500, false, true, 1100, 2200);
        CHECK(isolated.read_g == 200 && isolated.write_g == 400);
        CHECK(totals->rd_g == 250 && totals->wr_g == 50);
    }
    Bandwidth_g link = bandwidth(true, 1500, 1000, 105, 500, 5, 100, 400);
    CHECK(link.rx_g == 200 && link.tx_g == 800 && link.peak_g == 800);
    link = bandwidth(true, 1500, 1000, 1, 500, 5, 100, 400);
    CHECK(link.rx_g == -1 && link.tx_g == -1 && link.peak_g == 400);
    samples[1].ppid_g = 301;
    samples[2].ppid_g = 777;
    CHECK(in_tree(snapshot, 2, 0));
    samples[1].start_g = 160;
    CHECK(!in_tree(snapshot, 2, 0));
    samples[1].ppid_g = 404;
    samples[1].start_g = 190;
    CHECK(!in_tree(snapshot, 2, 0));
    Record_g children[2] = {{.pid_g = 301, .key_g = expected, .family_g = 1, .child_g = 1}};
    Identity_g member = {0};
    sl_Record_g rs = {children, 2};
    sl_Identity_g selection = {&member, 1};
    CHECK(group_size(rs, 1) == 1 && capture_members(snapshot, rs, 1, selection));
    CHECK(group_includes(selection, 301, 170) && !group_includes(selection, 301, 171));
    p->key_g++;
    CHECK(!capture_members(snapshot, rs, 1, selection));
    p->pid_g = 555;
    CHECK(by_pid(snapshot, 301) == -1);
    CHECK(end_command(true, true, true, false) == A_GROUP_END);
    CHECK(end_command(true, false, true, true) == A_BULK);
    CHECK(end_command(false, false, false, true) == 0);
    CHECK(!force_command(A_GROUP_END) && !force_command(A_MARKED_END) && force_command(A_TREE));
    CHECK(window_state(T_PROMPT, true, true, true, false) == T_OPEN);
    CHECK(window_state(T_HUNG, true, true, false, true) == T_PROMPT);
    CHECK(window_state(T_HUNG, false, false, false, true) == T_EXITED);
    Target_g invalidState = {.state_g = INT_MAX};
    TaskCounts_g bad = task_counts(SLICE(Target, &invalidState, 1));
    CHECK(bad.failed_g == 1 && !reviewable(bad) && !is_pending(INT_MAX) && !may_act(-1));
    CHECK(!follow_window(T_OPEN) && follow_window(T_PROMPT) && is_pending(T_STOPPING));
    TaskCounts_g pending = {.windowless_g = 1};
    CHECK(task_progress(pending, true, false).tag == Progress_g_Done_g_k);
    CHECK(task_progress(pending, false, false).tag == Progress_g_OfferReview_g_k);
    pending.prompt_g = 1;
    CHECK(task_progress(pending, false, false).tag == Progress_g_UserPrompt_g_k);
    CHECK(next_wakeup(40, 300, true, 42, true, 50, 49, false) == 2);
    CHECK(next_wakeup(40, 300, false, 0, false, 0, 39, true) == 300);
    Scroll_g up = scroll_plan(1, 9, 10, 2);
    Scroll_g down = scroll_plan(-1, 9, 10, 2);
    CHECK(up.kept_g == 3 && up.width_g == 6 && down.kept_g == 3);
    CHECK(!scroll_plan(4, 9, 10, 2).kept_g && !scroll_plan(1, 3, 10, 2).kept_g);
    CHECK(target_set(A_TREE, false).tag == TargetSet_g_None_g_k);
    CHECK(target_set(A_GROUP_END, false).tag == TargetSet_g_Group_g_k);
    CHECK(target_set(A_CLOSE, true).tag == TargetSet_g_Single_g_k);
    CHECK(review_choice(A_TASK_KILL, true, false, false, false, false, false).tag == ReviewChoice_g_Dismiss_g_k);
    CHECK(review_choice(A_TASK_KILL, true, false, true, false, false, false).tag == ReviewChoice_g_Recheck_g_k);
    CHECK(review_choice(A_TASK_WAIT, true, false, true, false, false, false).tag == ReviewChoice_g_Wait_g_k);
    CHECK(review_choice(A_TASK_ADMIN, false, true, false, false, true, false).tag == ReviewChoice_g_Dismiss_g_k);
    CHECK(review_choice(A_TASK_ADMIN, false, true, false, false, false, false).tag == ReviewChoice_g_Elevate_g_k);
    CHECK(trim_choice(1, 3, 0).tag == TrimChoice_g_Ignore_g_k);
    CHECK(trim_choice(1, 4, 1).tag == TrimChoice_g_Start_g_k);
    Trim_g trim[4] = {{0}, {.selected_g = true}, {0}, {.selected_g = true}};
    sl_Trim_g list = {trim, N(trim)};
    Extent_g glyphCell = {8, 20};
    CHECK(grid_extent((Extent_g){100000, 100000}, glyphCell).w_g == 1024);
    CHECK(grid_extent((Extent_g){0, 0}, glyphCell).h_g == 1 && min_window(glyphCell, true).h_g == 80);
    Bounds_g fitted = fit_window((Bounds_g){400, 400, 50, 30}, (Bounds_g){-500, 0, 500, 400}, glyphCell, false);
    CHECK(fitted.x_g == -500 && fitted.y_g == 60 && fitted.w_g == 500 && fitted.h_g == 340);
    TrimBatch_g runTrim = {0};
    CHECK(take_trim(&runTrim, list, 0, 0) == 1 && runTrim.cursor_g == 2);
    CHECK(take_trim(&runTrim, list, 1, 8) == -1 && runTrim.cursor_g == 2);
    CHECK(take_trim(&runTrim, list, 0, 0) == 3 && take_trim(&runTrim, list, 0, 0) == -1);
    TrimStep_g firstStep = trim_step(list, 0, 0, 0), lastStep = trim_step(list, 2, 1, 7);
    CHECK(firstStep.tag == TrimStep_g_Apply_g_k && firstStep.u.v_Apply_g.index_g == 1);
    CHECK(lastStep.tag == TrimStep_g_Apply_g_k && lastStep.u.v_Apply_g.index_g == 3);
    CHECK(trim_step(list, 2, 1, 8).tag == TrimStep_g_Pause_g_k && trim_step(list, 2, 3, 1).tag == TrimStep_g_Pause_g_k);
    CHECK(trim_step(list, -1, 0, 0).tag == TrimStep_g_Complete_g_k);
    CHECK(trim_phase(false, 10, 0, 0, 1).tag == TrimPhase_g_Wait_g_k);
    CHECK(trim_phase(true, 10, 10, 1, 1).tag == TrimPhase_g_Finish_g_k);
    CHECK(trim_wait(true, 100, 104, 999).next_g == 604 && !trim_wait(false, 100, 104, 999).update_g);

    ResidentBytes_g residentTest = {0};
    ModuleBytes_g modules[11] = {0};
    PageOwner_g owners[] = {{.index_g = 1}, {.index_g = 9}, {.index_g = 10, .shared_g = 1},
                            {.index_g = 10, .shared_g = 1}};
    sl_ModuleBytes_g mapped = {modules, N(modules)};
    count_pages(&residentTest, mapped, (sl_PageOwner_g){owners, N(owners)}, 4096);
    CHECK(residentTest.priv_g == 8192 && residentTest.shareable_g == 8192 && residentTest.total_g == 16384);
    CHECK(residentTest.bytes_g.e[1] == 4096 && residentTest.bytes_g.e[6] == 4096);
    CHECK(order_modules(mapped, false) == 3 && modules[0].shareable_g == 8192);
    CHECK(order_modules((sl_ModuleBytes_g){modules, 3}, true) == 3 && modules[2].shareable_g == 8192);
    CHECK(!sample_report(1949, 1000, false, false, false) && sample_report(1950, 1000, false, false, false));
    CHECK(!sample_report(3000, 1000, false, true, false) && sample_report(3000, 1000, true, true, false));
    {
        U bases[] = {0x1000}, handles[] = {0x1000, 0x2000};
        Ownership_g flags = region_flags(0x1000, 0x1000, KEYS(bases, 1), KEYS(handles, 2), false, false);
        CHECK(flags.primary_g && !flags.secondary_g);
        HeapBreakdown_g incomplete = {0};
        HeapPage_g partial = {.busy_g = 128};
        account_other(&incomplete, &partial, flags, 4096);
        CHECK(incomplete.bytes_g.e[O_UNKNOWN] == 4096 && !incomplete.busy_g && incomplete.total_g == 4096);
        flags = region_flags(0x2000, 0x1000, KEYS(bases, 1), KEYS(handles, 2), false, false);
        CHECK(flags.secondary_g && !flags.primary_g);
        BufferSpan_g edge = {0x1fff, 2}, sampler = {0x1000, 4096};
        flags = page_flags(0x2000, 4096, sampler, SLICE(BufferSpan, &edge, 1), flags);
        CHECK(!flags.sampler_g && flags.edge_g && flags.secondary_g);
        BufferSpan_g top = {UINT64_MAX - 20, 40};
        CHECK(page_flags(UINT64_MAX - 4095, 4096, top, SLICE(BufferSpan, NULL, 0), (Ownership_g){0}).sampler_g);
        CHECK(!page_flags(0, 4096, top, SLICE(BufferSpan, NULL, 0), (Ownership_g){0}).sampler_g);
    }
    HeapBreakdown_g totalsTest = {.walked_g = true, .canSum_g = true};
    HeapPage_g fragment = {.busy_g = 2000, .idle_g = 1000};
    account_other(&totalsTest, &fragment, (Ownership_g){0}, 4096);
    CHECK(totalsTest.busy_g == 2000 && totalsTest.bytes_g.e[1] == 4096 && totalsTest.canSum_g);
    fragment.overlap_g = true;
    account_other(&totalsTest, &fragment, (Ownership_g){0}, 4096);
    CHECK(!totalsTest.canSum_g && totalsTest.busy_g == 2000 && totalsTest.total_g == 8192);
    account_other(&totalsTest, &fragment, (Ownership_g){.sampler_g = true, .edge_g = true}, 4096);
    CHECK(totalsTest.bytes_g.e[8] == 4096 && totalsTest.defaultBytes_g == 8192);

    CHECK(open_row(0, true, true, false, false).tag == OpenRow_g_Properties_g_k);
    CHECK(open_row(0, false, true, false, false).tag == OpenRow_g_End_g_k);
    CHECK(open_row(0, true, false, false, false).tag == OpenRow_g_None_g_k);
    CHECK(open_row(3, true, true, false, false).tag == OpenRow_g_Startup_g_k);
    CHECK(click_row(0, -2, false, false, false, false, false, false).u.v_Fold_g.bit_g == 2);
    CHECK(click_row(0, -101, false, false, false, false, false, false).tag == RowClick_g_Ignore_g_k);
    CHECK(click_row(5, 0, false, true, false, false, false, false).u.v_Command_g.id_g == A_MARK);
    CHECK(click_row(0, 0, true, true, false, false, false, false).u.v_Command_g.id_g == A_EXPAND);
    int ids[] = {-1, 0, -100, 1, 2};
    U selectedKeys[3] = {0};
    Record_g candidates[3] = {{.key_g = 12}, {.key_g = 42, .child_g = -1}, {.key_g = 87}};
    sl_Record_g options = {candidates, 3};
    CHECK(extend_marks(options, INTS(ids, 5), KEYS(selectedKeys, 3), 0, -1, 4) == 2);
    CHECK(selectedKeys[0] == 12 && selectedKeys[1] == 87);
    CHECK(extend_marks(options, INTS(ids, 5), KEYS(selectedKeys, 3), 2, 4, 0) == 2);
    // Dedicated scratch slots at the end of the two reservations. No real process is touched.
    W full[260];
    each (i, 259)
        full[i] = i % 2 ? L'窗' : L'Ω';
    full[259] = 0;
    Process longProc = {0};
    Usage longHistory = {0};
    longProc.longSlot = storeName(longProc.name, processNames, MAXR - 1, full);
    longHistory.longSlot = storeName(longHistory.name, historyNames, MAXR - 1, full);
    CHECK(longProc.longSlot == MAXR && !wcscmp(processName(&longProc), full));
    CHECK(longHistory.longSlot == MAXR && !wcscmp(historyName(&longHistory), full));
    Process moved = longProc;
    moved.longSlot = storeName(moved.name, processNames, MAXR - 2, processName(&longProc));
    full[0] = L'Z';
    longProc.longSlot = storeName(longProc.name, processNames, MAXR - 1, full);
    CHECK(processName(&moved)[0] == L'Ω' && historyName(&longHistory)[0] == L'Ω');
    full[31] = 0;
    moved.longSlot = storeName(moved.name, processNames, MAXR - 2, full);
    CHECK(!moved.longSlot && !wcscmp(processName(&moved), full));
    full[31] = L'A';
    full[32] = 0;
    moved.longSlot = storeName(moved.name, processNames, MAXR - 2, full);
    CHECK(moved.longSlot && !wcscmp(processName(&moved), full));
    Wheel_g fractional = wheel_input(55, 120, false, false, false, false, false, false);
    CHECK(fractional.carry_g == 55 && fractional.delta_g == 0);
    Wheel_g wheel = wheel_input(fractional.carry_g + 70, 120, false, false, false, false, false, false);
    CHECK(wheel.target_g.tag == WheelTarget_g_Table_g_k && wheel.delta_g == -3 && wheel.carry_g == 5);
    CHECK(wheel_input(-240, 120, true, true, true, true, true, false).target_g.tag == WheelTarget_g_Note_g_k);
    CHECK(wheel_input(-120, 120, true, false, false, false, false, false).delta_g == 9);
    CHECK(scroll_thumb(3, 20, 200) == 0 && scroll_thumb(25, 20, 200) == 180 && !scroll_thumb(1, 1, 3));
    DialogInput_g dialog = {.limit_g = 20, .offset_g = 4, .height_g = 10, .options_g = 1};
    CHECK(dialog_key(VK_PRIOR, false, dialog).u.v_Note_g.offset_g == 0);
    CHECK(dialog_key(VK_DOWN, false, dialog).u.v_Note_g.offset_g == 5);
    dialog.reduction_g = true;
    CHECK(dialog_key(VK_SPACE, false, dialog).tag == DialogKey_g_Stay_g_k);
    dialog.cursor_g = 2;
    CHECK(dialog_key(VK_SPACE, false, dialog).tag == DialogKey_g_Choose_g_k);
    Pointer_g click = {.region_g = 1007, .prev_g = 1007, .current_g = 123, .captured_g = 456};
    CHECK(!pointer_action(click, false, false, false, false, false).click_g);
    click.captured_g = 123;
    CHECK(pointer_action(click, false, false, false, false, false).click_g);
    CHECK(pointer_action(click, false, false, true, false, false).index_g == 7);
    CHECK(pointer_action(click, false, false, false, true, false).gesture_g.tag == Gesture_g_Ignore_g_k);
    click.selectable_g = true;
    CHECK(pointer_action(click, false, false, false, true, false).gesture_g.tag == Gesture_g_Activate_g_k);

    // The model writes offsets only. Restore the arena cursor after these isolated rows.
    int cursorBefore = used;
    Record_g row = {0};
    service_row(&row, 4, 123);
    CHECK(!wcscmp(arena + row.text_g.e[1], L"Running") && row.val_g.e[2] == 123);
    event_row(&row, 3, 65535);
    CHECK(!wcscmp(arena + row.text_g.e[1], L"Warning") && row.val_g.e[2] == 65535);
    connection_row(&row, 1000, 1, 2);
    CHECK(!wcscmp(arena + row.text_g.e[2], L"TCP6") && !wcscmp(arena + row.text_g.e[5], L"Listening"));
    startup_row(&row, 2, -1);
    CHECK(!wcscmp(arena + row.text_g.e[1], L"Disabled") && row.ref_g == 2);
    history_rows((sl_Record_g){&row, 1}, history);
    CHECK(row.val_g.e[2] == totals[0].ticks_g && row.val_g.e[4] == totals[0].rd_g);
    DWORD session;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &session)) {
        session_row(&row, session, true, false);
        Sample_g self = {.pid_g = GetCurrentProcessId(), .cpu_g = 2.75, .mem_g = 365};
        session_totals((sl_Record_g){&row, 1}, (sl_Sample_g){&self, 1});
        CHECK(row.val_g.e[3] == 1 && row.val_g.e[4] == 2.75 && row.val_g.e[5] == 365);
        session_totals((sl_Record_g){&row, 1}, (sl_Sample_g){NULL, 0});
        CHECK(!row.val_g.e[3] && !row.val_g.e[4] && !row.val_g.e[5]);
    }
    used = cursorBefore;
    gs_u32 grid[90];
    each (i, N(grid))
        grid[i] = i;
    reuse_rows((sl_u32){grid, N(grid)}, 9, 2, up);
    CHECK(grid[38] == 47 && grid[37] == 37 && !grid[65] && grid[71] == 71);
    reuse_rows((sl_u32){grid, N(grid)}, 9, 2, down);
    CHECK(!grid[38] && grid[37] == 37 && grid[65] == 65 && grid[71] == 71);
}
