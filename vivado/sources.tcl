# Source list of the retro konsol (also read by tests/run_tests.sh: keep one file per add_files line).
add_files hw/xilinx_prims.vhd
add_files hw/t65/T65_Pack.vhd
add_files hw/t65/T65_ALU.vhd
add_files hw/t65/T65_MCode.vhd
add_files hw/t65/T65.vhd
add_files hw/konsol_pkg.vhd
add_files hw/bram.vhd
add_files hw/bram_dp.vhd
add_files hw/bram_banked.vhd
add_files hw/spi_flash_reader.vhd
add_files hw/ppu.vhd
add_files hw/display_io.vhd
add_files hw/ps2_rx.vhd
add_files hw/uart.vhd
add_files hw/input_io.vhd
add_files hw/apu.vhd
add_files hw/timer_io.vhd
add_files hw/clock_reset.vhd
add_files hw/vga_timing.vhd
add_files hw/seg7.vhd
add_files hw/konsol_core.vhd
add_files hw/konsol_top.vhd
add_files sw/build/boot.mem
add_files sw/build/cart_00.mem
add_files sw/build/cart_01.mem
add_files sw/build/cart_02.mem
add_files sw/build/cart_03.mem
add_files sw/build/cart_04.mem
add_files sw/build/cart_05.mem
add_files sw/build/cart_06.mem
add_files sw/build/cart_07.mem
add_files sw/build/cart_08.mem
add_files sw/build/cart_09.mem
add_files sw/build/cart_0a.mem
add_files sw/build/cart_0b.mem
add_files sw/build/cart_0c.mem
add_files sw/build/cart_0d.mem
add_files sw/build/cart_0e.mem
add_files sw/build/cart_0f.mem
add_files sw/build/cart_10.mem
add_files sw/build/cart_11.mem
add_files sw/build/cart_12.mem
add_files sw/build/cart_13.mem
add_files sw/build/cart_14.mem
add_files sw/build/cart_15.mem
add_files sw/build/cart_16.mem
add_files sw/build/cart_17.mem
add_files sw/build/cart_18.mem
add_files sw/build/cart_19.mem
add_files sw/build/cart_1a.mem
add_files sw/build/cart_1b.mem
add_files sw/build/cart_1c.mem
add_files sw/build/cart_1d.mem
add_files sw/build/cart_1e.mem
add_files sw/build/cart_1f.mem
add_files sw/build/cart_20.mem
add_files sw/build/cart_21.mem
add_files sw/build/cart_22.mem
add_files sw/build/cart_23.mem
add_files sw/build/cart_24.mem
add_files sw/build/cart_25.mem
add_files sw/build/cart_26.mem
add_files sw/build/cart_27.mem
add_files sw/build/cart_28.mem
add_files sw/build/cart_29.mem
add_files sw/build/cart_2a.mem
add_files sw/build/cart_2b.mem
add_files sw/build/cart_2c.mem
add_files sw/build/cart_2d.mem
add_files sw/build/cart_2e.mem
add_files sw/build/cart_2f.mem
add_files sw/build/cart_30.mem
add_files sw/build/cart_31.mem
add_files sw/build/cart_32.mem
add_files sw/build/cart_33.mem
add_files sw/build/cart_34.mem
add_files sw/build/cart_35.mem
add_files sw/build/cart_36.mem
add_files sw/build/cart_37.mem
add_files sw/build/cart_38.mem
add_files sw/build/cart_39.mem
add_files sw/build/cart_3a.mem
add_files sw/build/cart_3b.mem
add_files sw/build/cart_3c.mem
add_files sw/build/cart_3d.mem
add_files sw/build/cart_3e.mem
add_files sw/build/cart_3f.mem
add_files sw/build/cart_40.mem
add_files sw/build/cart_41.mem
add_files sw/build/cart_42.mem
add_files sw/build/cart_43.mem
add_files sw/build/cart_44.mem
add_files sw/build/cart_45.mem
add_files sw/build/cart_46.mem
add_files sw/build/cart_47.mem
add_files sw/build/cart_48.mem
add_files sw/build/cart_49.mem
add_files sw/build/cart_4a.mem
add_files sw/build/cart_4b.mem
add_files sw/build/cart_4c.mem
add_files sw/build/cart_4d.mem
add_files sw/build/cart_4e.mem
add_files sw/build/cart_4f.mem
add_files sw/build/cart_50.mem
add_files sw/build/cart_51.mem
add_files sw/build/cart_52.mem
add_files sw/build/cart_53.mem
add_files sw/build/cart_54.mem
add_files sw/build/cart_55.mem
add_files sw/build/cart_56.mem
add_files sw/build/cart_57.mem
add_files sw/build/cart_58.mem
add_files sw/build/cart_59.mem
add_files sw/build/cart_5a.mem
add_files sw/build/cart_5b.mem
add_files sw/build/cart_5c.mem
add_files sw/build/cart_5d.mem
add_files sw/build/cart_5e.mem
add_files sw/build/cart_5f.mem
add_files -fileset constrs_1 constr/nexys4ddr.xdc
add_files -fileset sim_1 hw/sim/xilinx_prims_sim.vhd
add_files -fileset sim_1 hw/sim/tb_vga_timing.vhd
add_files -fileset sim_1 hw/sim/tb_konsol_k0.vhd
add_files -fileset sim_1 hw/sim/tb_cpu_k1.vhd
add_files -fileset sim_1 hw/sim/tb_ppu.vhd
add_files -fileset sim_1 hw/sim/tb_ppu_cpu.vhd
add_files -fileset sim_1 sw/build/ppucpu.mem
add_files -fileset sim_1 hw/sim/tb_input.vhd
add_files -fileset sim_1 hw/sim/tb_apu.vhd
add_files -fileset sim_1 hw/sim/tb_uart_cpu.vhd
add_files -fileset sim_1 sw/build/iotest.mem
add_files -fileset sim_1 hw/sim/tb_boot.vhd
add_files -fileset sim_1 hw/sim/spi_flash_model.vhd
add_files -fileset sim_1 hw/sim/tb_flash_boot.vhd
add_files -fileset sim_1 hw/sim/tb_game.vhd
add_files -fileset sim_1 sw/build/cart_flash.mem
add_files -fileset sim_1 sw/build/carttest_00.mem
add_files -fileset sim_1 sw/build/carttest_01.mem
add_files -fileset sim_1 sw/build/carttest_02.mem
add_files -fileset sim_1 sw/build/carttest_03.mem
add_files -fileset sim_1 sw/build/carttest_04.mem
add_files -fileset sim_1 sw/build/carttest_05.mem
add_files -fileset sim_1 sw/build/carttest_06.mem
add_files -fileset sim_1 sw/build/carttest_07.mem
add_files -fileset sim_1 sw/build/carttest_08.mem
add_files -fileset sim_1 sw/build/carttest_09.mem
add_files -fileset sim_1 sw/build/carttest_0a.mem
add_files -fileset sim_1 sw/build/carttest_0b.mem
add_files -fileset sim_1 sw/build/carttest_0c.mem
add_files -fileset sim_1 sw/build/carttest_0d.mem
add_files -fileset sim_1 sw/build/carttest_0e.mem
add_files -fileset sim_1 sw/build/carttest_0f.mem
add_files -fileset sim_1 sw/build/carttest_10.mem
add_files -fileset sim_1 sw/build/carttest_11.mem
add_files -fileset sim_1 sw/build/carttest_12.mem
add_files -fileset sim_1 sw/build/carttest_13.mem
add_files -fileset sim_1 sw/build/carttest_14.mem
add_files -fileset sim_1 sw/build/carttest_15.mem
add_files -fileset sim_1 sw/build/carttest_16.mem
add_files -fileset sim_1 sw/build/carttest_17.mem
add_files -fileset sim_1 sw/build/carttest_18.mem
add_files -fileset sim_1 sw/build/carttest_19.mem
add_files -fileset sim_1 sw/build/carttest_1a.mem
add_files -fileset sim_1 sw/build/carttest_1b.mem
add_files -fileset sim_1 sw/build/carttest_1c.mem
add_files -fileset sim_1 sw/build/carttest_1d.mem
add_files -fileset sim_1 sw/build/carttest_1e.mem
add_files -fileset sim_1 sw/build/carttest_1f.mem
add_files -fileset sim_1 sw/build/carttest_20.mem
add_files -fileset sim_1 sw/build/carttest_21.mem
add_files -fileset sim_1 sw/build/carttest_22.mem
add_files -fileset sim_1 sw/build/carttest_23.mem
add_files -fileset sim_1 sw/build/carttest_24.mem
add_files -fileset sim_1 sw/build/carttest_25.mem
add_files -fileset sim_1 sw/build/carttest_26.mem
add_files -fileset sim_1 sw/build/carttest_27.mem
add_files -fileset sim_1 sw/build/carttest_28.mem
add_files -fileset sim_1 sw/build/carttest_29.mem
add_files -fileset sim_1 sw/build/carttest_2a.mem
add_files -fileset sim_1 sw/build/carttest_2b.mem
add_files -fileset sim_1 sw/build/carttest_2c.mem
add_files -fileset sim_1 sw/build/carttest_2d.mem
add_files -fileset sim_1 sw/build/carttest_2e.mem
add_files -fileset sim_1 sw/build/carttest_2f.mem
add_files -fileset sim_1 sw/build/carttest_30.mem
add_files -fileset sim_1 sw/build/carttest_31.mem
add_files -fileset sim_1 sw/build/carttest_32.mem
add_files -fileset sim_1 sw/build/carttest_33.mem
add_files -fileset sim_1 sw/build/carttest_34.mem
add_files -fileset sim_1 sw/build/carttest_35.mem
add_files -fileset sim_1 sw/build/carttest_36.mem
add_files -fileset sim_1 sw/build/carttest_37.mem
add_files -fileset sim_1 sw/build/carttest_38.mem
add_files -fileset sim_1 sw/build/carttest_39.mem
add_files -fileset sim_1 sw/build/carttest_3a.mem
add_files -fileset sim_1 sw/build/carttest_3b.mem
add_files -fileset sim_1 sw/build/carttest_3c.mem
add_files -fileset sim_1 sw/build/carttest_3d.mem
add_files -fileset sim_1 sw/build/carttest_3e.mem
add_files -fileset sim_1 sw/build/carttest_3f.mem
add_files -fileset sim_1 sw/build/carttest_40.mem
add_files -fileset sim_1 sw/build/carttest_41.mem
add_files -fileset sim_1 sw/build/carttest_42.mem
add_files -fileset sim_1 sw/build/carttest_43.mem
add_files -fileset sim_1 sw/build/carttest_44.mem
add_files -fileset sim_1 sw/build/carttest_45.mem
add_files -fileset sim_1 sw/build/carttest_46.mem
add_files -fileset sim_1 sw/build/carttest_47.mem
add_files -fileset sim_1 sw/build/carttest_48.mem
add_files -fileset sim_1 sw/build/carttest_49.mem
add_files -fileset sim_1 sw/build/carttest_4a.mem
add_files -fileset sim_1 sw/build/carttest_4b.mem
add_files -fileset sim_1 sw/build/carttest_4c.mem
add_files -fileset sim_1 sw/build/carttest_4d.mem
add_files -fileset sim_1 sw/build/carttest_4e.mem
add_files -fileset sim_1 sw/build/carttest_4f.mem
add_files -fileset sim_1 sw/build/carttest_50.mem
add_files -fileset sim_1 sw/build/carttest_51.mem
add_files -fileset sim_1 sw/build/carttest_52.mem
add_files -fileset sim_1 sw/build/carttest_53.mem
add_files -fileset sim_1 sw/build/carttest_54.mem
add_files -fileset sim_1 sw/build/carttest_55.mem
add_files -fileset sim_1 sw/build/carttest_56.mem
add_files -fileset sim_1 sw/build/carttest_57.mem
add_files -fileset sim_1 sw/build/carttest_58.mem
add_files -fileset sim_1 sw/build/carttest_59.mem
add_files -fileset sim_1 sw/build/carttest_5a.mem
add_files -fileset sim_1 sw/build/carttest_5b.mem
add_files -fileset sim_1 sw/build/carttest_5c.mem
add_files -fileset sim_1 sw/build/carttest_5d.mem
add_files -fileset sim_1 sw/build/carttest_5e.mem
add_files -fileset sim_1 sw/build/carttest_5f.mem
add_files -fileset sim_1 sw/build/cputest.mem
