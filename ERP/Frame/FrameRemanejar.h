#pragma once

#include "ClassRemanejamento.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"
#include <wx/spinctrl.h>
#include <memory>

// Troca as contas escolhidas por outras, com novos vencimentos e, se for o caso, um acrescimo ou um desconto. Com mais de
// uma conta nova, passa pela FrameParcelas.
class FrameRemanejar : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se nao puderem ser remanejadas juntas.
    FrameRemanejar(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const std::vector<wxString>& ids);

private:
    std::shared_ptr<ClassDatabase> database;
    ClassRemanejamento remanejamento;
    const ClassRemanejamento::Antigas antigas;
    wxTextCtrl* m_txtAcrescimo;
    wxTextCtrl* m_txtDesconto;
    wxSpinCtrl* m_spnContas;
    DateTextCtrl* m_txtVencimento;
    wxTextCtrl* m_txtDocumento;
    wxTextCtrl* m_txtHistorico;
    wxStaticText* m_lblTotal;

    Decimal Total(void) const; // lanca ERPException se um valor nao for valido
    void MostrarTotal(void);
    bool Remanejar(void); // false se a pessoa desistir. Lanca ERPException
};
