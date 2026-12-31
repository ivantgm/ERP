#pragma once

#include <wx/string.h>
#include <stdexcept>
#include <string>

// Base das excecoes do programa. Mensagem() ja vem pronta para mostrar ao
// usuario. "catch (const ERPException& e)" captura qualquer uma delas.
class ERPException : public std::runtime_error
{
public:
    explicit ERPException(const wxString& mensagem)
        : std::runtime_error(mensagem.utf8_string()), mensagem(mensagem) {}
    const wxString& Mensagem(void) const { return mensagem; }

private:
    wxString mensagem;
};

// Valor invalido em um campo. Campo() e o caminho dele no JSON, como
// "/endereco/rua", para a tela levar o foco ate la.
class CampoException : public ERPException
{
public:
    CampoException(const wxString& mensagem, const std::string& campo) : ERPException(mensagem), campo(campo) {}
    const std::string& Campo(void) const { return campo; }

private:
    std::string campo;
};

// O valor de um campo unico e de um registro excluido, que pode ser restaurado.
class ExcluidoException : public CampoException
{
public:
    ExcluidoException(const wxString& mensagem, const std::string& campo, const wxString& chave)
        : CampoException(mensagem, campo), chave(chave) {}
    const wxString& Chave(void) const { return chave; } // do registro excluido

private:
    wxString chave;
};

// Em um cadastro que herda de outro (ver "herda" em ClassEstrutura): o valor de um campo
// unico ja e de um registro do cadastro de origem. Aqui() diz se ele ja tem tambem este
// cadastro, e entao da para abrir, ou se ainda nao, e da para usar o que ja existe.
class ExistenteException : public CampoException
{
public:
    ExistenteException(const wxString& mensagem, const std::string& campo, const wxString& chave, bool aqui)
        : CampoException(mensagem, campo), chave(chave), aqui(aqui) {}
    const wxString& Chave(void) const { return chave; }
    bool Aqui(void) const { return aqui; }

private:
    wxString chave;
    bool aqui;
};

// A pessoa desistiu no meio de uma acao: a tela continua como estava, sem mensagem.
class AcaoCanceladaException : public ERPException
{
public:
    AcaoCanceladaException(void) : ERPException(L"Ação cancelada.") {}
};

// Falhas das classes de banco de dados.
class DatabaseException : public ERPException
{
public:
    using ERPException::ERPException;
};

// Falhas de login e de cadastro de usuario.
class UsuarioException : public ERPException
{
public:
    using ERPException::ERPException;
};

// Falhas nas conexoes cadastradas no config.db.
class ConfigException : public ERPException
{
public:
    using ERPException::ERPException;
};
