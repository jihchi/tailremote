#include "tr_encoder.h"
#include "tr_input.h"
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

static atomic_bool received;

static void packet(const tr_encoded_pkt_t *pkt, void *unused) {
    (void)unused;
    if (pkt->is_keyframe && pkt->size > 4 && !pkt->data[0] && !pkt->data[1] &&
        (pkt->data[2] == 1 || (!pkt->data[2] && pkt->data[3] == 1)))
        atomic_store(&received, true);
}

static void frame(const tr_frame_t *f, void *encoder) {
    tr_encoder_encode(encoder, f, true);
}

int main(void) {
    tr_display_t output;
    if (tr_capture_list_displays(&output, 1) != 1 || !output.primary ||
        !output.id[0] || output.width <= 0 || output.height <= 0) {
        fprintf(stderr, "No labwc output detected\n");
        return 1;
    }
    printf("%s %dx%d\n", output.id, output.width, output.height);
    tr_input_t *input = tr_input_create_for_display(output.id);
    if (!input) return 2;
    tr_input_mouse_move(input, .5, .5);
    tr_input_destroy(input);
    tr_encoder_cfg_t cfg = {.width=640, .height=360, .fps=30, .bitrate_bps=1000000};
    tr_encoder_t *encoder = tr_encoder_create(&cfg, packet, NULL);
    if (!encoder) return 3;
    printf("encoder: %s\n", tr_encoder_backend_name(encoder));
    tr_capture_t *capture = tr_capture_create(output.id, 30, frame, encoder);
    if (!capture || tr_capture_start(capture) != 0) return 4;
    for (int i = 0; i < 100 && !atomic_load(&received); ++i) usleep(50000);
    tr_capture_destroy(capture);
    tr_encoder_destroy(encoder);
    return atomic_load(&received) ? 0 : 5;
}
