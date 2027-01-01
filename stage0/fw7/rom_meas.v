// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) Luke Esau.
//
// A measurement for issue 22, not part of any release (mkise.py
// --rom-meas, stage0/test-roms/rom-meas/README.md): what the cart sees
// while the console's /WR is low in a write to $0000-$7FFF. On the first
// Game Boy Color CPU (CPU CGB) such writes in double speed change bytes of
// the game in U9 (stage0/test-roms/mbc1-test/README.md).
//
// One signal at a time, picked by the test ROM, is watched in each write:
//
//    0-15  A0-A15 high           48  U4 selected (mem_ce4_n low)
//   16-31  A0-A15 low            49  the write enable low (mem_we_n)
//   32-39  D0-D7 high            50  the write enable low with U9 selected
//   40-47  D0-D7 low             51  U9 not selected (mem_ce9_n high)
//                                53  the address pins released (mem_a_t)
//                                54  U4 and U9 both selected
//                                55  always (a check: every write counts)
//
// and a write is counted when the signal was true while /WR was low:
//
//   mode 0  at any time, for however short: a flip-flop's asynchronous set
//   mode 1  the same, in the first two to three cycles of clk_fx (81.8 MHz,
//           12.2 ns) after /WR fell
//   mode 2  the same, after those
//   mode 3  at two clock edges in a row: for 12 to 24 ns or longer
//
// A write counts for the total when A15 was low at its end, so the control
// writes below, which are save RAM writes, are left out.
//
// Control, by save RAM writes to $BFAx from a game (in kernel mode they are
// ignored and everything is off, as in wr_meas.v):
//
//   $5A to $BFA0      off
//   $5A to $BFA1      readout: a read of $A000-$BFFF returns, by its low two
//                     address bits, $A6, the count, the total, and
//                     {f, mode, 4'd1}
//   $5A to $BFA8      clear the counts and measure
//   $A0 + f to $BFA2  two changes to try (psram_ctrl.v ROM_MEAS):
//                       f bit 0  U4 is selected only once the address has
//                                been a save RAM access for three cycles
//                       f bit 1  the same, and U9 stays selected until A15
//                                has been high for three cycles
//   $A0 + m to $BFA4  the mode
//   $C0 + s to $BFA3  the signal

module rom_meas (
    input clk,
    input rst_n,                    // the console's /RESET
    input wr_n,
    input [15:0] a,
    input [7:0] d,
    input kernel_mode,
    input ce4_n, ce9_n, we_n, a_t,  // the memory pins' logic (psram_ctrl)
    output reg en,                  // readout
    output reg [1:0] f,
    output reg [7:0] q
);
    // not in the pads' input registers: the netlist export and the
    // simulation models (stage0/sim) know only the one the stock design uses
    (* iob = "false" *) reg [2:0] w_s;
    (* iob = "false" *) reg [1:0] r_s;
    reg [1:0] k_s;
    (* iob = "false" *) reg [15:0] a1;
    (* iob = "false" *) reg [7:0] d1;
    reg [15:0] a2, ca;
    reg [7:0] d2, cd;
    initial begin w_s = 0; r_s = 0; k_s = 2'b11; end
    always @(posedge clk) begin
        w_s <= {w_s[1:0], !wr_n};
        r_s <= {r_s[0], !rst_n};
        k_s <= {k_s[0], kernel_mode};
        a1 <= a; a2 <= a1;
        d1 <= d; d2 <= d1;
        if (w_s[1]) begin ca <= a2; cd <= d2; end      // the last sample taken in the write
    end
    wire rose = !w_s[1] & w_s[2];

    reg armed;
    reg [1:0] mode;
    reg [5:0] sel;
    reg [7:0] n, tot;
    initial begin en = 0; armed = 0; f = 0; mode = 0; sel = 0; n = 0; tot = 0; end

    // the signal
    wire [63:0] src = {8'd0, 1'b1, !ce4_n & !ce9_n, a_t, 1'b0, ce9_n, !we_n & !ce9_n, !we_n, !ce4_n,
                       ~d, d, ~a, a};
    wire x = src[sel] & !wr_n;
    wire early = !w_s[2];
    wire set = x & (mode == 2'd0 | mode == 2'd1 & early | mode == 2'd2 & !early);
    reg c, cl;
    reg [2:0] x_s;
    initial begin c = 0; cl = 0; x_s = 0; end
    always @(posedge clk or posedge set)
        if (set) c <= 1'b1;
        else if (rose) c <= 1'b0;

    wire ctl = ca[15:4] == 12'hbfa & !k_s[1];
    always @(posedge clk) begin
        x_s <= {x_s[1:0], x};
        if (rose) cl <= 0;
        else if (x_s[1] & x_s[2]) cl <= 1;

        if (rose) begin
            if (armed & !ca[15]) begin
                if (tot != 8'hff) tot <= tot + 8'd1;
                if ((mode == 2'd3 ? cl : c) & n != 8'hff) n <= n + 8'd1;
            end
            if (ctl) begin
                if (cd == 8'h5a) begin
                    en <= ca[3:0] == 4'd1;
                    armed <= ca[3];
                    if (ca[3]) begin n <= 0; tot <= 0; end
                end
                else if (cd[7:2] == 6'b101000 & ca[3:0] == 4'd2) f <= cd[1:0];
                else if (cd[7:2] == 6'b101000 & ca[3:0] == 4'd4) mode <= cd[1:0];
                else if (cd[7:6] == 2'b11 & ca[3:0] == 4'd3) sel <= cd[5:0];
            end
        end
        if (r_s[1] | k_s[1]) begin en <= 0; armed <= 0; f <= 0; end
    end

    always @* case (a[1:0])
        2'd0: q = 8'ha6;
        2'd1: q = n;
        2'd2: q = tot;
        2'd3: q = {f, mode, 4'd1};
    endcase
endmodule
