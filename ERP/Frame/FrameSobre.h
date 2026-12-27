#pragma once

#include "FrameBasico.h"

// Nome do programa, licenca e onde saber mais.
class FrameSobre : public FrameBasico<wxDialog>
{
public:
    explicit FrameSobre(wxWindow* parent);
};
