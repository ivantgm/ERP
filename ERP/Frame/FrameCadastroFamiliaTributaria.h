#pragma once

#include "FrameCadastro.h"

// Familias tributarias: o NCM, a origem e as regras de impostos de um tipo de produto, uma regra
// para cada situacao e periodo. Nao confunda com a familia de produtos.
class FrameCadastroFamiliaTributaria : public FrameCadastro
{
public:
    FrameCadastroFamiliaTributaria(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void Gravar(void) override;

private:
    void ConferirRegra(const Json& regra, const wxString& qual) const;
};
