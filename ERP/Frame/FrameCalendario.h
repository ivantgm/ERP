#pragma once

#include "FrameBasico.h"
#include <wx/calctrl.h>

// Calendario para escolher uma data, que o DateTextCtrl abre embaixo dele. Dois cliques ou
// Enter escolhem o dia.
class FrameCalendario : public FrameBasico<wxDialog>
{
public:
    FrameCalendario(wxWindow* campo, const wxDateTime& data);

    wxDateTime Data(void) const { return m_calendario->GetDate().GetDateOnly(); }

private:
    wxCalendarCtrl* m_calendario;

    void Posicionar(const wxWindow* campo);
};
