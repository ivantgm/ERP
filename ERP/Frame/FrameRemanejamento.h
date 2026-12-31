#pragma once

#include "ClassRemanejamento.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// As contas antigas e as novas do remanejamento que criou uma conta, e o botao para desfazer.
class FrameRemanejamento : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se a conta nao veio de um.
    FrameRemanejamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id);

    bool Desfez(void) const { return desfez; }
    // Uma das antigas, que voltou depois de desfazer.
    const wxString& Antiga(void) const { return antiga; }

private:
    ClassRemanejamento remanejamento;
    const wxString primeira; // das novas
    wxString antiga;
    bool desfez = false;

    void Desfazer(void);
};
