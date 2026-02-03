#pragma once

#include <memory>

#include "object.h"
#include <tokenizer.h>

PObj Read(Tokenizer* tokenizer, bool inside_list = false);