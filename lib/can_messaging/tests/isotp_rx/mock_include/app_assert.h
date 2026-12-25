#pragma once

#include <zephyr/ztest.h>

#define ASSERT_SOFT(ERR_CODE)           zassert_equal(ERR_CODE, 0)
#define ASSERT_SOFT_BOOL(BOOLEAN_VALUE) zassert_true(BOOLEAN_VALUE)
#define ASSERT_HARD_BOOL(BOOLEAN_VALUE) zassert_true(BOOLEAN_VALUE)
