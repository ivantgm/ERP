#pragma once

#include "FrameCadastroPessoa.h"

// Empresas que emitem as notas: uma pessoa mais os campos da tabela empresa (ver "herda"
// em ClassEstrutura), com a aba Fiscal, da NF-e, da NFC-e e do certificado digital.
class FrameCadastroEmpresa : public FrameCadastroPessoa
{
public:
    FrameCadastroEmpresa(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;

private:
    void ConferirRegime(const Json& registro) const;
    void ConferirListas(Json& registro) const; // percentuais do Simples e inscricoes de ST
};
