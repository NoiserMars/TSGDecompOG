#ifndef ASURA_CODEFREESTATEMENT_H
#define ASURA_CODEFREESTATEMENT_H

// DOES_NOTHING: stands in for a statement compiled out of the release build (disabled debug or assert line).
// NOTE: these still count towards a function's size when the compiler decides whether to inline it, so they stay
// where the original has them.
#define ASURA_CODE_FREE_STATEMENT ((void)0)

#endif
