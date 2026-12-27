// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) Luke Esau.
//
// A measurement for issue 22, not part of any release (mkise.py
// --wr-meas, stage0/test-roms/write-timing/README.md): times the console's
// writes to the save RAM in cycles of clk_fx (81.8 MHz, 12.2 ns) and
// keeps the smallest and the largest time.
//
// The console's /WR, address and data go through two flip-flops each, so
// a time is good to one cycle either way. The FPGA has room for one timer,
// so a run measures one of these, for each write to U4:
//
//   0 su  the address's last change to /WR falling
//   1 wl  /WR low
//   2 ah  /WR rising to the address's next change, 0 if it changed while
//         /WR was low
//   3 ds  /WR falling to the data's last change while /WR was low, 0 if
//         it did not change
//   4 dh  /WR rising to the data's next change
//   5 aw  the address's first change while /WR was low to /WR rising,
//         only for writes that have one
//
// A write of $5A to $BFAx controls it: $BFA0 off, $BFA1 readout, $BFA8 + m
// clear and measure m. These are save RAM writes like any other, so they
// reach the cart on every console (a write to the echo RAM, used at first,
// did not on a Game Boy Advance), and the byte lands in the save RAM too.
// Only a game can do it: in kernel mode the writes are ignored and the
// readout is held off, so nothing the menu or the boot code writes can
// take the $A000 window away from them.
// During readout a read of $A000-$BFFF returns, by its low two address
// bits: $A5, the smallest, the largest, and the number of times taken (up
// to $FF), in place of the save RAM (gb_data_out).

module wr_meas (
    input clk,
    input rst_n,                    // the console's /RESET
    input wr_n,
    input [15:0] a,
    input [7:0] d,
    input kernel_mode,              // the menu or the boot code is running, not a game
    input sel,                      // the address is a U4 access (psram_ctrl)
    output reg en,                  // readout
    output reg [7:0] q
);
    // the pins, through two flip-flops; a third for the edges
    reg [2:0] w_s;
    reg [1:0] s_s, r_s, k_s;
    reg [15:0] a1, a2, a3;
    reg [7:0] d1, d2, d3;
    initial begin w_s = 0; s_s = 0; r_s = 0; k_s = 2'b11; end
    always @(posedge clk) begin
        w_s <= {w_s[1:0], !wr_n};
        s_s <= {s_s[0], sel};
        r_s <= {r_s[0], !rst_n};
        k_s <= {k_s[0], kernel_mode};
        a1 <= a; a2 <= a1; a3 <= a2;
        d1 <= d; d2 <= d1; d3 <= d2;
    end
    wire w = w_s[1], w_d = w_s[2];
    wire s = s_s[1];
    wire fell = w & !w_d;           // /WR fell
    wire rose = !w & w_d;
    wire a_chg = a2 != a3;
    wire d_chg = d2 != d3;

    reg armed, act, post, a_in_w, pend, hit;
    reg [2:0] m;
    reg [3:0] hit_n;
    reg [7:0] c, st, v, lo, hi, n;
    initial begin en = 0; armed = 0; act = 0; post = 0; pend = 0; hit = 0; c = 0; m = 0; lo = 8'hff; hi = 0; n = 0; end
    wire m_su = m == 3'd0, m_wl = m == 3'd1, m_ah = m == 3'd2, m_ds = m == 3'd3, m_dh = m == 3'd4, m_aw = m == 3'd5;
    wire done = rose & act;         // a U4 write ended
    wire in_w = w & act & !fell;
    // where a time starts, where it ends, and when it is taken
    wire ref = m_su ? a_chg : m_wl | m_ds ? fell : m_ah | m_dh ? rose : a_chg & in_w & !a_in_w;
    wire at_rose = m_ah ? a_chg | a_in_w : d_chg;
    wire cand = m_su ? fell & armed & s
              : m_wl ? done
              : m_ah ? a_chg & post | done & at_rose
              : m_ds ? d_chg & in_w
              : m_dh ? d_chg & post | done & at_rose
              :        done & a_in_w;
    wire take = m_ds ? done : pend;

    always @(posedge clk) begin
        c <= c + 8'd1;
        if (ref) st <= c;
        if (m_ds & fell) v <= 0;
        else if (cand) v <= ref ? 8'd0 : c - st;
        pend <= cand & !m_ds;

        if (fell) begin act <= armed & s; a_in_w <= 0; post <= 0; end
        else begin
            if (a_chg & in_w) a_in_w <= 1;
            if (done) begin act <= 0; post <= !at_rose; end
            else if (cand) post <= 0;
        end

        if (take) begin
            if (v < lo) lo <= v;
            if (v > hi) hi <= v;
            if (n != 8'hff) n <= n + 8'd1;
        end

        // the control writes
        if (fell) hit <= 0;
        else if (w & a2[15:4] == 12'hbfa & d2 == 8'h5a & !k_s[1]) begin hit <= 1; hit_n <= a2[3:0]; end
        if (rose & hit) begin
            en <= hit_n == 4'd1;
            armed <= hit_n[3];
            if (hit_n[3]) begin m <= hit_n[2:0]; lo <= 8'hff; hi <= 0; n <= 0; end
        end
        if (r_s[1] | k_s[1]) begin en <= 0; armed <= 0; end
    end

    always @* case (a[1:0])
        2'd0: q = 8'ha5;
        2'd1: q = lo;
        2'd2: q = hi;
        2'd3: q = n;
    endcase
endmodule
