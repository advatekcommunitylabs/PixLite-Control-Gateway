/* SPDX-License-Identifier: MIT */
#include "app/framework/include/af.h"
#include "zap-cluster-command-parser.h"

enum { home_automation_profile = 0x0104 };

void sl_zigbee_af_network_steering_complete_cb(sl_status_t status,
                                                uint8_t beacons,
                                                uint8_t attempts,
                                                uint8_t final_state)
{
    (void)beacons;
    (void)final_state;
    sl_zigbee_app_debug_println("PixLite light join status=%lu attempts=%u",
                                 (unsigned long)status, attempts);
}

bool sl_zigbee_af_pre_command_received_cb(sl_zigbee_af_cluster_command_t *command)
{
    const sl_zigbee_aps_frame_t *aps = command->apsFrame;
    const bool multicast = command->type == SL_ZIGBEE_INCOMING_MULTICAST;
    const bool unicast = command->type == SL_ZIGBEE_INCOMING_UNICAST;
    if (!aps || aps->profileId != home_automation_profile ||
        !(multicast || (unicast && sl_zigbee_af_contains_server(aps->destinationEndpoint, aps->clusterId))) ||
        !command->clusterSpecific || command->mfgSpecific ||
        command->direction != ZCL_DIRECTION_CLIENT_TO_SERVER) {
        return false;
    }

    if (aps->clusterId == ZCL_SCENES_CLUSTER_ID || aps->clusterId == ZCL_ON_OFF_CLUSTER_ID ||
        aps->clusterId == ZCL_LEVEL_CONTROL_CLUSTER_ID) {
        sl_zigbee_app_debug_println("PixLite light ZCL cluster=0x%04x command=0x%02x sequence=%u src=0x%04x ep=%u %s group=0x%04x",
                                     aps->clusterId, command->commandId, command->seqNum, command->source,
                                     aps->destinationEndpoint, multicast ? "multicast" : "unicast",
                                     multicast ? aps->groupId : 0);
    }

    if (aps->clusterId == ZCL_SCENES_CLUSTER_ID && command->commandId == ZCL_RECALL_SCENE_COMMAND_ID) {
        sl_zcl_scenes_cluster_recall_scene_command_t recall;
        if (zcl_decode_scenes_cluster_recall_scene_command(command, &recall) == SL_ZIGBEE_ZCL_STATUS_SUCCESS) {
            sl_zigbee_app_debug_println("PixLite light Recall Scene sequence=%u ep=%u group=0x%04x scene=%u",
                                         command->seqNum, aps->destinationEndpoint, recall.groupId, recall.sceneId);
        }
    }

    // Let the SDK's standard light server process the command. The probe
    // observes a hub's traffic without using it to change any PixLite.
    return false;
}

void sl_zigbee_af_radio_needs_calibrating_cb(void)
{
    sl_mac_calibrate_current_channel();
}
