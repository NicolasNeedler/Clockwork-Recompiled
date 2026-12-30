# The v0.3.0-alpha journal excludes CGRAM. Clock Tower reuses palettes
# within the field. Replay the two ports alongside the display registers.
set(ppu_source "${r}/snes/ppu.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ppu_source}")
file(READ "${ppu_source}" code)
function(replace_once old new)
 string(FIND "${code}" "${old}" pos)
 if(pos EQUAL -1)
  message(FATAL_ERROR "Unexpected SNESRecomp PPU version: ${old}")
 endif()
 string(REPLACE "${old}" "${new}" code "${code}")
 set(code "${code}" PARENT_SCOPE)
endfunction()
replace_once("case 0x2121: case 0x2122:                          /* CGRAM port */" "")
replace_once("  PpuRasterEntry e[PPU_RASTER_MAX];" [=[
  uint16_t colors[256];
  uint8_t address, second, latch;
  PpuRasterEntry e[PPU_RASTER_MAX];]=])
replace_once("  f->hdmaen = g_snesrecomp_last_hdmaen;" [=[
  memcpy(f->colors, ppu->cgram, sizeof f->colors);
  f->address = ppu->cgramPointer;
  f->second = ppu->cgramSecondWrite;
  f->latch = ppu->cgramBuffer;
  f->hdmaen = g_snesrecomp_last_hdmaen;]=])
replace_once("} s_raster_port;" [=[
  uint16_t colors[256];
  uint8_t address, second, latch;
} s_raster_port;]=])
replace_once("  ppu->oamAdr = s_raster_port.oamAdr;" [=[
  memcpy(ppu->cgram, s_raster_port.colors, sizeof s_raster_port.colors);
  ppu->cgramPointer = s_raster_port.address;
  ppu->cgramSecondWrite = s_raster_port.second;
  ppu->cgramBuffer = s_raster_port.latch;
  ppu->oamAdr = s_raster_port.oamAdr;]=])
replace_once("  s_raster_port.oamAdr = ppu->oamAdr;" [=[
  memcpy(s_raster_port.colors, ppu->cgram, sizeof s_raster_port.colors);
  s_raster_port.address = ppu->cgramPointer;
  s_raster_port.second = ppu->cgramSecondWrite;
  s_raster_port.latch = ppu->cgramBuffer;
  memcpy(ppu->cgram, f->colors, sizeof f->colors);
  ppu->cgramPointer = f->address;
  ppu->cgramSecondWrite = f->second;
  ppu->cgramBuffer = f->latch;
  s_raster_port.oamAdr = ppu->oamAdr;]=])
# The beam driver replays HDMA between whole lines. A consecutive pair
# of CPU writes to a BG scroll port can straddle that artificial boundary.
# Preserve the low byte for the second write even if HDMA used the shared
# latch for another layer. Do not alter HDMA itself or independent writes.
replace_once("static int s_raster_next;" [=[
static int s_raster_next;
#ifndef __SWITCH__
unsigned ct_scroll_pairs, ct_scroll_errors;
#endif]=])
replace_once("      raster_replay(ppu, reg, val);" [=[
      const PpuRasterEntry *pair = NULL;
      if (reg >= 0x210d && reg <= 0x2114 && s_raster_next > 0) {
        const PpuRasterEntry *prev = &f->e[s_raster_next - 1];
        if (prev->reg == reg && prev->key + 1 == f->e[s_raster_next].key) {
          pair = prev;
          ppu->scrollPrev = prev->val;
          if (reg & 1) ppu->scrollPrev2 = prev->val;
        }
      }
      raster_replay(ppu, reg, val);
#ifndef __SWITCH__
      if (pair) {
        const unsigned layer = (reg - 0x210d) / 2;
        const unsigned actual = (reg & 1) ? ppu->hScroll[layer] : ppu->vScroll[layer];
        ct_scroll_pairs++;
        if (actual != (((val << 8) | pair->val) & 0x3ff)) ct_scroll_errors++;
      }
#else
      (void)pair;
#endif]=])
# The beam driver draws lines 1..224 using journal keys for lines 0..223.
# Commit the last H-blank after drawing, before replaying the next field.
# Otherwise a BG1SC write on line 224 is lost on the next Quick Start.
replace_once("  if (!s_raster_armed || !s_raster_rendering) return;
  s_raster_rendering = 0;" [=[
  if (!s_raster_armed || !s_raster_rendering) return;
  if (s_raster_have_completed) ppu_rasterApplyLine(ppu, 224);
  s_raster_rendering = 0;]=])
# INIDISP fades act on 5-bit components. Expanding to RGB888 first
# leaked sub-levels into black and changed the palette during transitions.
replace_once("((i << 3) | (i >> 2)) * ppu_brightness / 15;"
             "((i * ppu_brightness / 15) << 3) | ((i * ppu_brightness / 15) >> 2);")
list(REMOVE_ITEM hw "${ppu_source}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/ct_ppu.c" CONTENT "${code}" @ONLY)
list(APPEND hw "${CMAKE_CURRENT_BINARY_DIR}/ct_ppu.c")
