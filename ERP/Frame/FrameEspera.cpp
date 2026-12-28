#include "FrameEspera.h"
#include <wx/gauge.h>
#include <chrono>

FrameEspera::FrameEspera(wxWindow* parent, const wxString& texto, std::future<void>& tarefa)
    : FrameBasico(parent, wxID_ANY, "Aguarde", wxDefaultPosition, wxDefaultSize, wxCAPTION), tarefa(tarefa), timer(this)
{
    SetEscapeId(wxID_NONE);
    m_gauge = new wxGauge(this, wxID_ANY, 100, wxDefaultPosition, FromDIP(wxSize(360, 14)));
    m_lblTempo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(new wxStaticText(this, wxID_ANY, texto), 0, wxALL, 14);
    sizer->Add(m_gauge, 0, wxEXPAND | wxLEFT | wxRIGHT, 14);
    sizer->Add(m_lblTempo, 0, wxEXPAND | wxALL, 14);
    SetSizerAndFit(sizer);
    CentreOnParent();
    Bind(wxEVT_CLOSE_WINDOW, [](wxCloseEvent& event) { event.Veto(); });
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { Conferir(); });
    timer.Start(100);
}

void FrameEspera::Conferir(void)
{
    if (tarefa.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        timer.Stop();
        EndModal(wxID_OK);
        return;
    }
    m_gauge->Pulse();
    const wxString tempo = wxString::Format("%ld s", (wxDateTime::Now() - inicio).GetSeconds().ToLong());
    if (m_lblTempo->GetLabel() != tempo) {
        m_lblTempo->SetLabel(tempo);
    }
}

void FrameEspera::Esperar(wxWindow* parent, const wxString& texto, const std::function<void(void)>& tarefa)
{
    std::future<void> futura = std::async(std::launch::async, tarefa);
    {
        const wxBusyCursor ampulheta;
        if (futura.wait_for(std::chrono::milliseconds(400)) == std::future_status::ready) {
            futura.get();
            return;
        }
    }
    FrameEspera(parent, texto, futura).ShowModal();
    futura.get();
}
