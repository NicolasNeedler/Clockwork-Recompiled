#include "beam_frame_driver.c"
// Keep the driver's private interrupt continuation beside the guest snapshot.
// Build this translation unit instead of compiling the driver twice.
uint32_t ct_beam_state(void){
    return s_resume_pc | ((uint32_t)s_wai_halted<<24);
}
void ct_beam_restore(uint32_t state){
    s_resume_pc=state&0xffffff;
    s_wai_halted=(state>>24)&1;
    ppu_rasterReset();
}
