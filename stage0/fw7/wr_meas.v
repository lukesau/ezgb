// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) Luke Esau.
//
// A measurement for issue 22, not part of any release (mkise.py
// --wr-meas, stage0/test-roms/write-timing/README.md): watches the
// address lines during the console's writes to the save RAM, in cycles of
// clk_fx (81.8 MHz, 12.2 ns).
//
// The console's /WR, address and data go through two flip-flops each, so
// a time is good to one cycle either way. The FPGA is full, so a run takes
// one of these, for each write to U4:
//
//   0 al  /WR falling to the address's last change while /WR was low, for
//         the writes that have one: the largest, and how many such
//         writes (up to $FF)
//   1 mk  the address lines that changed while /WR was low, one bit a
//         line, A0-A7 in place of the smallest and A8-A15 in place of the
//         largest
//
// The first version (git history) timed the whole write: the address
// before /WR, /WR low, the address and the data after it.
//
// A write of $5A to $BFAx controls it: $BFA0 off, $BFA1 readout, $BFA8 + m
// clear and take m. These are save RAM writes like any other, so they
// reach the cart on every console (a write to the echo RAM, used at first,
// did not on a Game Boy Advance), and the byte lands in the save RAM too.
// A write of $A0 + f to $BFA2 turns two changes to the save RAM write on
// and off, so that a test ROM can try them without another firmware:
//
//   f bit 0  A0 to the chip is held from before /WR fell until two or
//            three cycles after it rose (a0_x)
//   f bit 1  the write starts two to three cycles after /WR fell (we_ok)
//
// Only a game can do it: in kernel mode the writes are ignored and the
// readout is held off, so nothing the menu or the boot code writes can
// take the $A000 window away from them.
// During readout a read of $A000-$BFFF returns, by its low two address
// bits: $A5, the smallest, the largest, and the number, in place of the
// save RAM (gb_data_out).

module wr_meas (
    input clk,
    input rst_n,                    // the console's /RESET
    input wr_n,
    input [15:0] a,
    input [7:0] d,
    input kernel_mode,              // the menu or the boot code is running, not a game
    input sel,                      // the address is a U4 access (psram_ctrl)
    output reg en,                  // readout
    output a0_x,                    // A0 for the save RAM
    output we_ok,                   // the save RAM write may be on
    output reg [7:0] q
);
    // the pins, through two flip-flops; a third of /WR for the edges
    reg [2:0] w_s;
    reg [1:0] s_s, r_s, k_s;
    reg [15:0] a1, a2, a3;
    reg [7:0] d1, d2;
    initial begin w_s = 0; s_s = 0; r_s = 0; k_s = 2'b11; end
    always @(posedge clk) begin
        w_s <= {w_s[1:0], !wr_n};
        s_s <= {s_s[0], sel};
        r_s <= {r_s[0], !rst_n};
        k_s <= {k_s[0], kernel_mode};
        a1 <= a; a2 <= a1; a3 <= a2;
        d1 <= d; d2 <= d1;
    end
    wire w = w_s[1], w_d = w_s[2];
    wire fell = w & !w_d;           // /WR fell
    wire rose = !w & w_d;
    wire [15:0] a_x = a2 ^ a3;
    wire a_chg = |a_x;

    reg armed, act, a_in_w, hit, hit_f, a0_h, m;
    reg [1:0] f;
    reg [3:0] hit_n;
    reg [7:0] t, v, lo, hi, n;
    initial begin en = 0; armed = 0; act = 0; hit = 0; f = 0; m = 0; lo = 0; hi = 0; n = 0; end
    wire in_w = w & act & !fell;

    // the changes to the write
    assign a0_x = f[0] & (!wr_n | w_s[0] | w_s[1]) ? a0_h : a[0];
    assign we_ok = !f[1] | w_s[2];

    always @(posedge clk) begin
        if (!(w_s[0] | w_s[1])) a0_h <= a2[0];
        // t: cycles since /WR fell; v: t at the address's last change
        if (fell) begin t <= 8'd1; act <= armed & s_s[1]; a_in_w <= 0; end
        else begin
            if (t != 8'hff) t <= t + 8'd1;
            if (a_chg & in_w) begin
                a_in_w <= 1;
                v <= t;
                if (m) begin lo <= lo | a_x[7:0]; hi <= hi | a_x[15:8]; end
            end
            if (rose) act <= 0;
        end
        if (rose & act & a_in_w & !m) begin
            if (v > hi) hi <= v;
            if (n != 8'hff) n <= n + 8'd1;
        end

        // the control writes
        if (fell) hit <= 0;
        else if (w & a2[15:4] == 12'hbfa & !k_s[1]) begin
            if (d2 == 8'h5a) begin hit <= 1; hit_f <= 0; hit_n <= a2[3:0]; end
            else if (d2[7:2] == 6'b101000 & a2[3:0] == 4'd2) begin hit <= 1; hit_f <= 1; hit_n <= {2'b0, d2[1:0]}; end
        end
        if (rose & hit) begin
            if (hit_f) f <= hit_n[1:0];
            else begin
                en <= hit_n == 4'd1;
                armed <= hit_n[3];
                if (hit_n[3]) begin m <= hit_n[0]; lo <= 0; hi <= 0; n <= 0; end
            end
        end
        if (r_s[1] | k_s[1]) begin en <= 0; armed <= 0; f <= 0; end
    end

    always @* case (a[1:0])
        2'd0: q = 8'ha5;
        2'd1: q = lo;
        2'd2: q = hi;
        2'd3: q = n;
    endcase
endmodule
