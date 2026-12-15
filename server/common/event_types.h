#pragma once

// Values for EventRec::evType 
enum EventType {
    EV_SIGNUP = 1,          // targetId = user id, valueA = role
    EV_REPORT = 2,          // targetId = new hazard id, valueB = expiresAt
    EV_CONFIRM = 3,         // valueA = new confirms, valueB = new expiresAt, valueC = reporter reputation
    EV_FIXED_VOTE = 4,      // valueA = new fixedVotes, valueC = 1 if it became FIXED
    EV_EXPIRED = 5,
    EV_UNDO = 6,
    EV_REMOVED = 7,
    EV_RESTORE = 8,         // valueB = new expiresAt
    EV_CONFIG_CHANGED = 9   // valueA = number of settings changed
};
