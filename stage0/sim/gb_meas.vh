// The ROM write measurement (stage0/fw7/rom_meas.v) and the two select
// changes a game can switch on (psram_ctrl.v ROM_MEAS), on the netlist of
// a ROM_MEAS=1 build: each signal and mode with and without a short wrong
// address after /WR falls, then the save RAM with the changes on.
`ifndef GB_START_NS
`define GB_START_NS 31000000
`endif
reg rst_seen = 0;
always #10 if (P62 === 1'b0) rst_seen = 1;
integer T, SU, WL, AH, G, ph, it, nbad, ntot, RS;
reg [15:0] GX = 16'h5000;
reg [7:0] mn, mt, mk;
reg [7:0] q;
reg [15:0] pc;
task wr(input [15:0] a, input [7:0] d);
    begin
        gb_a = a; #(SU); gb_d = d; gb_doe = 1; gb_wr_n = 0;
        if (G > 0) begin gb_a = a ^ GX; #(G); gb_a = a; #(WL - G); end else #(WL);
        gb_wr_n = 1; #(AH); gb_doe = 0;
    end
endtask
task rd(input [15:0] a, output [7:0] d);
    begin gb_a = a; #(T - RS); d = gb_q; #(RS); end
endtask
task fetch; begin rd(pc, q); pc = pc + 1; end endtask
task chk(input [15:0] a, input [7:0] bank, input [79:0] what);
    reg [7:0] got;
    begin
        rd(a, q); got = q ^ a[7:0] ^ a[15:8] ^ 8'h40; // tag: o ^ o>>8 ^ bank, o = a - $4000
        ntot = ntot + 1;
        if (got !== bank) begin
            nbad = nbad + 1;
            if (nbad <= 12) $display("BAD %0s T=%0d AH=%0d G=%0d ph=%0d it=%0d: bank %h for %h (595=%h)", what, T, AH, G, ph, it, got, bank, bank_);
        end
    end
endtask
wire [7:0] bank_ = bank;
integer npulse, X, i, nb;
realtime tf;
reg mon = 0;
always @(negedge P40) if (mon) tf = $realtime;
always @(posedge P40) if (mon) begin
    npulse = npulse + 1;
    if (npulse <= 3) $display("   WE low %0.1f ns (U4 /CE %b, U9 /CE %b at the end)", $realtime - tf, P60, P52);
end
// a write to a whose address turns into b for x ns before /WR rises
task wr_end(input [15:0] a, input [15:0] b, input integer x);
    begin
        gb_a = a; #(SU); gb_d = 8'h00; gb_doe = 1; gb_wr_n = 0; #(WL);
        gb_a = b; #(x); gb_wr_n = 1; #(5); gb_a = 16'h0230; #(55); gb_doe = 0; #(100);
    end
endtask
task hazard(input [15:0] a, input [15:0] b);
    begin
        for (X = 2; X <= 44; X = X + 6) begin
            npulse = 0; mon = 1;
            for (ph = 0; ph < 13; ph = ph + 1) begin #(ph + 1); wr_end(a, b, X); end
            mon = 0;
            $display("write %h, address %h for %0d ns before /WR rises: WE opened %0d of 13", a, b, X, npulse);
        end
    end
endtask
task saves(input integer t, input integer su, input integer wl, input integer g);
    begin
        T = t; SU = su; WL = wl; RS = 40; G = g; AH = 14; nb = 0;
        for (ph = 0; ph < 13; ph = ph + 1) begin
            #(ph + 1);
            for (i = 0; i < 8; i = i + 1) wr(16'hA900 + i, 8'h30 + ph * 8 + i);
            for (i = 0; i < 8; i = i + 1) begin rd(16'hA900 + i, q); if (q !== ((8'h30 + ph * 8 + i) & 8'hFF)) nb = nb + 1; end
        end
        $display("save RAM writes T=%0d G=%0d: %0d wrong of 104", t, g, nb);
    end
endtask

// signal s, mode m: eight writes of d to a with the address a ^ gx for g ns after /WR falls
task meas(input [5:0] s, input [1:0] m, input [15:0] a, input [7:0] d, input [15:0] gx, input integer g);
    begin
        G = 0;
        wr(16'hBFA3, 8'hC0 | s); #100; wr(16'hBFA4, 8'hA0 | m); #100; wr(16'hBFA8, 8'h5A); #100;
        GX = gx; G = g;
        for (i = 0; i < 8; i = i + 1) begin #(i + 3); wr(a, d); #200; end
        G = 0;
        wr(16'hBFA1, 8'h5A); #100;
        rd(16'hA001, mn); rd(16'hA002, mt); rd(16'hA000, mk);
        wr(16'hBFA0, 8'h5A); #100;
        $display("signal %0d mode %0d, %h to %h, address ^%h for %0d ns: count %0d of %0d (mark %h)", s, m, d, a, gx, g, mn, mt, mk);
    end
endtask
initial begin
    #(`GB_START_NS);
    rst_seen = 0;
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7FC0, 8'h02);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7F37, 8'h01);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7FC4, 8'h00);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7FC1, 8'h3F);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7FC2, 8'h00);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7FC3, 8'h5C);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7F31, 8'h00);
    gb_write(16'h7F32, 8'h00);
    gb_write(16'h7FF0, 8'hE4);
    gb_write(16'h2000, 8'h01);
    gb_write(16'h3000, 8'h00);
    gb_write(16'h7F00, 8'hE1);
    gb_write(16'h7F10, 8'hE2);
    gb_write(16'h7F20, 8'hE3);
    gb_write(16'h7FE0, 8'h80);
    gb_write(16'h7FF0, 8'hE4);
    wait (rst_seen); wait (P62 === 1'b1); rst_seen = 0; #10000;
    gb_write(16'h0000, 8'h0A); gb_write(16'h2100, 8'h03); gb_write(16'h4100, 8'h00);
    gb_read(16'h4080, q); $display("start: %h at $4080 (bank %h)", q, q ^ 8'h80 ^ 8'h40 ^ 8'h40);
    T = 477; SU = 171; WL = 183; RS = 40; G = 0; AH = 14;
    meas(55, 0, 16'h6100, 8'h00, 16'h0000, 0);
    meas(15, 0, 16'h6100, 8'h00, 16'h0000, 0);
    meas(15, 0, 16'h6100, 8'h00, 16'h8000, 3);
    meas(15, 1, 16'h6100, 8'h00, 16'h8000, 3);
    meas(15, 2, 16'h6100, 8'h00, 16'h8000, 3);
    meas(15, 3, 16'h6100, 8'h00, 16'h8000, 3);
    meas(15, 3, 16'h6100, 8'h00, 16'h8000, 40);
    meas(30, 0, 16'h6100, 8'h00, 16'h0000, 0);
    meas(30, 0, 16'h6100, 8'h00, 16'h4000, 3);
    meas(32, 0, 16'h6100, 8'h00, 16'h0000, 0);
    meas(40, 0, 16'h6100, 8'h00, 16'h0000, 0);
    meas(48, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(49, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(50, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(51, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(51, 0, 16'h6100, 8'h00, 16'h0000, 0);
    meas(53, 0, 16'h6100, 8'h00, 16'h8000, 5);
    wr(16'hBFA2, 8'hA1); #100;
    $display("f = 1");
    meas(48, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(51, 0, 16'h6100, 8'h00, 16'hC000, 5);
    GX = 16'h5000; saves(477, 171, 183, 0); saves(477, 171, 183, 25);
    wr(16'hBFA2, 8'hA2); #100;
    $display("f = 2");
    meas(48, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(51, 0, 16'h6100, 8'h00, 16'hC000, 5);
    meas(51, 0, 16'h6100, 8'h00, 16'hC000, 20);
    meas(51, 0, 16'h6100, 8'h00, 16'hC000, 45);
    GX = 16'h5000; saves(477, 171, 183, 0); saves(477, 171, 183, 25);
    GX = 16'h5000; saves(954, 343, 366, 0);
    wr(16'hBFA2, 8'hA0); #100;
    $display("f = 0");
    meas(48, 0, 16'h6100, 8'h00, 16'hC000, 5);
    GX = 16'h5000; saves(477, 171, 183, 0);
    $finish;
end
