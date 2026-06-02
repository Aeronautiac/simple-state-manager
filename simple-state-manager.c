// proof of concept
// removed block cache
// state is more likely to change very often than action availability being
// checked. both require the same loop, but the cache requires extra work
// in key operations + slightly more memory usage

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define ACTION_SET_T uint8_t
#define STATE_T uint8_t
#define N_STATES 3
#define COUNT_T uint8_t

typedef enum : ACTION_SET_T {
  ACTION_ATTACK = 1 << 0,
  ACTION_RUN = 1 << 1,
  ACTION_JUMP = 1 << 2,
} Action;

typedef enum State : STATE_T {
  STATE_LIGHT_STUN = 1 << 0,
  STATE_HEAVY_STUN = 1 << 1,
  STATE_RUNNING = 1 << 2,
} StateAtom;

typedef struct {
  ACTION_SET_T block_actions;
  ACTION_SET_T cancel_actions;
} StateRules;

__always_inline StateRules state_rules(ACTION_SET_T block,
                                       ACTION_SET_T cancel) {
  StateRules sr = {
      .block_actions = block,
      .cancel_actions = cancel,
  };
  return sr;
}

typedef struct {
  StateRules rules[N_STATES];
  STATE_T curr_state;
} BitFSM;

// if handlers are NULL, nothing is executed
typedef struct {
  BitFSM fsm;
  COUNT_T state_counts[N_STATES];
  void (*change_handle)(STATE_T old, STATE_T new);
  void (*cancel_handle)(ACTION_SET_T cancel);
} StateManager;

// UB if state atom is invalid
__always_inline size_t idx(StateAtom state) { return __builtin_ctz(state); }

// UB if fsm is NULL
__always_inline void set_rules(BitFSM *restrict fsm, StateAtom state,
                               StateRules state_rules) {
  fsm->rules[idx(state)] = state_rules;
}

// UB if sm is NULL
__always_inline void add_state(StateManager *restrict sm, STATE_T state) {
  STATE_T old = sm->fsm.curr_state;
  STATE_T temp = state;

  while (temp > 0) {
    StateAtom s = temp & -temp;

    size_t s_idx = idx(s);
    sm->state_counts[s_idx]++;
    sm->fsm.curr_state |= s;

    if (sm->state_counts[s_idx] == 1 && sm->cancel_handle) {
      sm->cancel_handle(sm->fsm.rules[s_idx].cancel_actions);
    }

    temp &= (temp - 1);
  }

  if (old != sm->fsm.curr_state && sm->change_handle) {
    sm->change_handle(old, sm->fsm.curr_state);
  }
}

// UB if sm is NULL
__always_inline void remove_state(StateManager *restrict sm, STATE_T state) {
  STATE_T old = sm->fsm.curr_state;
  STATE_T temp = state;

  while (temp > 0) {
    StateAtom s = temp & -temp;

    size_t s_idx = idx(s);
    sm->state_counts[s_idx]--;
    if (sm->state_counts[s_idx] == 0) {
      sm->fsm.curr_state &= ~s;
    }

    temp &= (temp - 1);
  }

  if (old != sm->fsm.curr_state && sm->change_handle) {
    sm->change_handle(old, sm->fsm.curr_state);
  }
}

__always_inline bool has_state(StateManager *restrict sm, STATE_T state) {
  return sm->fsm.curr_state & state;
}

// UB if sm is NULL
__always_inline bool can_do_action(StateManager *restrict sm, Action act) {
  STATE_T temp = sm->fsm.curr_state;
  while (temp > 0) {
    StateAtom s = temp & -temp;
    size_t s_idx = idx(s);
    if (sm->fsm.rules[s_idx].block_actions & act) {
      return false;
    }
    temp &= (temp - 1);
  }
  return true;
}
