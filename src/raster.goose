// SPDX-License-Identifier: GPL-3.0-only
// A paint token is valid for one synchronous GDI pass. Only the host
// interprets it. No font, brush or device context survives in the model.
extern fn gdi_text(token: u64, x: i32, y: i32, style: u32, bold: bool, text: const u16[:]) -> bool;
extern fn gdi_rect(token: u64, x: i32, y: i32, w: i32, h: i32, style: u32);

fn bold_style(style: u32) -> bool {
    style == 3 || style == 9 || style == 14 || style == 17 ||
    (style >= 32 && style <= 39) || style == 58 || style == 59
}
fn symbol_cell(u: u16) -> bool {
    (u >= 0x2581 && u <= 0x2588) || (u >= 0x2800 && u < 0x2900) ||
    u == 0x25b0 || u == 0x2304 || u == 0x25aa || u == 0x258f || u == 0x25ac
}
fn at_least(n: i32, minimum: i32) -> i32 { if n < minimum { minimum } else { n } }
fn draw_symbol(token: u64, x: i32, y: i32, cw: i32, ch: i32, u: u16, style: u32) {
    if u == 0x25ac {
        gdi_rect(token, x, y + ch / 3, cw, at_least(ch / 3, 2), style);
    } else if u >= 0x2581 && u <= 0x2588 {
        let height = (((u as i32) - 0x2580) * ch + 4) / 8;
        gdi_rect(token, x, y + ch - height, at_least(cw - 1, 1), height, style);
    } else if u >= 0x2800 && u < 0x2900 {
        let mask: u16[8] = [1, 2, 4, 64, 8, 16, 32, 128];
        let size = at_least(cw / 4, 1);
        for bit, index in mask {
            if ((u - 0x2800) & bit) == 0 { continue; }
            let j = index as i32;
            gdi_rect(token, x + cw / 5 + (j / 4) * cw / 2, y + ch / 10 + (j % 4) * ch / 4,
                     size, size, style);
        }
    } else if u == 0x25b0 {
        let size = at_least(cw / 4, 1);
        for i in 3 {
            let j = i as i32;
            let h = (j + 1) * ch / 6;
            gdi_rect(token, x + j * (size + 1), y + ch * 3 / 4 - h, size, h, style);
        }
    } else if u == 0x2304 {
        for index in 3 {
            let i = index as i32;
            gdi_rect(token, x + cw / 2 - 3 + i, y + ch / 2 - 1 + i, 7 - i * 2, 1, style);
        }
    } else if u == 0x25aa {
        gdi_rect(token, x + 1, y + ch / 2 - cw / 3, cw - 2, cw - 2, style);
    } else {
        gdi_rect(token, x, y + 2, at_least(cw / 4, 1), ch - 4, style);
    }
}

// Combine contiguous cells before the native text call. Hardware graphs
// use exact cell geometry regardless of the selected font's glyph coverage.
export fn paint_strip(token: u64, x: i32, y: i32, cw: i32, ch: i32, cells: const u32[:], scratch: u16[:]) {
    if cw <= 0 || ch <= 0 || scratch.len < cells.len { return; }
    var start = 0;
    while start < cells.len {
        let style = cells[start] >> 16;
        var end = start;
        var special = false;
        while end < cells.len && cells[end] >> 16 == style {
            let code = (cells[end] & 0xffff) as u16;
            if symbol_cell(code) {
                special = true;
                scratch[end - start] = 32;
            } else { scratch[end - start] = code; }
            end++;
        }
        let left = x + (start as i32) * cw;
        if gdi_text(token, left, y, style, bold_style(style), scratch[..end - start]) && special {
            for i in start..end {
                let code = (cells[i] & 0xffff) as u16;
                if symbol_cell(code) { draw_symbol(token, x + (i as i32) * cw, y, cw, ch, code, style); }
            }
        }
        start = end;
    }
}
