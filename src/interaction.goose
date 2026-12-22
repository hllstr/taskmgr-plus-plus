// SPDX-License-Identifier: GPL-3.0-only
import pages;
import navigation;

// Policy is independent of Win32 message delivery. The host executes each
// returned intent only after this call, even for operations that send events.
enum DialogKey { Dismiss, Choose, Stay, Edit, Paste, Note { offset: i32 }, Select { index: i32 } }
struct DialogInput {
    limit: i32, offset: i32, height: i32, options: i32, visible: i32, cursor: i32,
    reduction: bool, editable: bool, nonempty: bool
}
export fn dialog_key(k: i32, ctrl: bool, d: DialogInput) -> DialogKey {
    if k == escape_key { return DialogKey.Dismiss; }
    let line = k == up_key || k == down_key;
    if d.limit > 0 && (!line || d.options <= 1) {
        let delta = movement(k, d.height, d.limit);
        if delta != 0 {
            return DialogKey.Note { within(d.offset + delta, 0, d.limit) };
        }
    }
    if d.reduction && k == space_key {
        return if d.cursor >= 2 { DialogKey.Choose } else { DialogKey.Stay };
    }
    if k == enter_key { return DialogKey.Choose; }
    if k == backspace_key && d.nonempty { return DialogKey.Edit; }
    if ctrl && k == 'V' && d.editable { return DialogKey.Paste; }
    let next = if k == home_key { 0 } else if k == end_key { d.options - 1 }
               else { d.cursor + movement(k, d.visible, d.options) };
    DialogKey.Select { next }
}

enum WheelTarget { Note, Choices, Hardware, Report, Horizontal, Table, None }
struct Wheel { carry: i32, delta: i32, target: WheelTarget }
export fn wheel_input(units: i32, quantum: i32, shift: bool, overlay: bool,
                      notes: bool, hardware: bool, report: bool, mini: bool) -> Wheel {
    assert(quantum > 0);
    let steps = units / quantum;
    let carry = units - steps * quantum;
    let delta = -steps * 3;
    if overlay && notes { return Wheel { carry, delta, WheelTarget.Note }; }
    if overlay { return Wheel { carry, -steps, WheelTarget.Choices }; }
    if hardware && !mini { return Wheel { carry, delta, WheelTarget.Hardware }; }
    if report && !mini { return Wheel { carry, delta, WheelTarget.Report }; }
    if steps != 0 && shift {
        return Wheel { carry, if steps > 0 { 8 } else { 9 }, WheelTarget.Horizontal };
    }
    Wheel { carry, delta, if mini { WheelTarget.None } else { WheelTarget.Table } }
}

struct Pointer {
    region: i32, prev: i32, hover: i32, page: i32,
    overlay: bool, drag: bool, mini: bool, selectable: bool,
    current: u64, captured: u64
}
enum Gesture { Ignore, Drag, Hover, Dismiss, Context, Activate, Capture, Release }
struct PointerAction {
    gesture: Gesture, interact: bool, remember: bool, click: bool, index: i32
}
export fn pointer_action(p: Pointer, motion: bool, right_down: bool, right_up: bool,
                         twice: bool, down: bool) -> PointerAction {
    let row = p.region >= 1000 && p.region < 30000;
    let thumb = p.region == 10;
    let lock = !motion && !p.overlay && (thumb || row);
    var result = PointerAction { Gesture.Ignore, lock, false, false, -1 };
    if right_down { return result; }
    if motion {
        if p.drag { result.gesture = Gesture.Drag; }
        else if p.hover != p.region {
            result.gesture = Gesture.Hover;
            if p.region >= 30000 { result.index = p.region - 30000; }
        }
    } else if right_up {
        if p.overlay { result.gesture = Gesture.Dismiss; }
        else {
            result.gesture = Gesture.Context;
            if row { result.index = p.region - 1000; }
            result.click = !p.mini;
        }
    } else if twice {
        if row && p.selectable && page_at(p.page) != Page.Settings { result.gesture = Gesture.Activate; }
    } else if down {
        result.gesture = Gesture.Capture;
        result.remember = row;
        result.click = thumb;
    } else {
        result.gesture = Gesture.Release;
        result.click = p.region == p.prev && (!row || p.current == p.captured);
    }
    result
}
export fn scroll_thumb(y: i32, visible: i32, count: i32) -> i32 {
    if visible <= 1 || count <= visible { return 0; }
    let offset = within(y - 4, 0, visible - 1);
    ((offset as i64) * (count - visible) / (visible - 1)) as i32
}
