#include "AIAssistant.h"
#include "Editor.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QClipboard>
#include <QApplication>
#include <QScrollBar>
#include <QRegularExpression>
#include <QMessageBox>
#include <QGroupBox>
#include <QFormLayout>

const QString AIAssistant::OPENAI_API_URL = "https://api.openai.com/v1/chat/completions";
const QString AIAssistant::DEFAULT_MODEL = "gpt-4o";

AIAssistant::AIAssistant(QWidget *parent)
  : QWidget(parent),
    chatHistory(nullptr),
    inputField(nullptr),
    sendButton(nullptr),
    clearButton(nullptr),
    insertCodeButton(nullptr),
    copyCodeButton(nullptr),
    statusLabel(nullptr),
    modelSelector(nullptr),
    networkManager(new QNetworkAccessManager(this)),
    activeEditor(nullptr),
    isLoading(false)
{
  setupUI();
  loadSettings();

  connect(networkManager, &QNetworkAccessManager::finished,
          this, &AIAssistant::onNetworkReply);
}

AIAssistant::~AIAssistant()
{
  saveSettings();
}

void AIAssistant::setupUI()
{
  auto *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(8, 8, 8, 8);
  mainLayout->setSpacing(8);

  // Model selector
  auto *modelLayout = new QHBoxLayout();
  auto *modelLabel = new QLabel(tr("Model:"), this);
  modelSelector = new QComboBox(this);
  modelSelector->addItem("GPT-4o (Recommended)", "gpt-4o");
  modelSelector->addItem("GPT-4o Mini (Faster)", "gpt-4o-mini");
  modelSelector->addItem("GPT-4 Turbo", "gpt-4-turbo");
  modelSelector->addItem("GPT-3.5 Turbo", "gpt-3.5-turbo");
  modelLayout->addWidget(modelLabel);
  modelLayout->addWidget(modelSelector, 1);
  mainLayout->addLayout(modelLayout);

  // Chat history
  chatHistory = new QTextEdit(this);
  chatHistory->setReadOnly(true);
  chatHistory->setPlaceholderText(tr("AI responses will appear here..."));
  chatHistory->setStyleSheet(
    "QTextEdit {"
    "  background-color: #1e1e1e;"
    "  color: #d4d4d4;"
    "  font-family: 'Consolas', 'Monaco', monospace;"
    "  font-size: 12px;"
    "  border: 1px solid #3c3c3c;"
    "  border-radius: 4px;"
    "}"
  );
  mainLayout->addWidget(chatHistory, 1);

  // Add welcome message
  addMessage(tr("Hello! I'm your OpenSCAD AI assistant. Describe the 3D model you'd like to create, "
                "and I'll generate the OpenSCAD code for you.\n\n"
                "Examples:\n"
                "- \"Create a gear with 20 teeth\"\n"
                "- \"Make a box with rounded corners\"\n"
                "- \"Design a phone stand\""), false);

  // Code action buttons
  auto *codeActionsLayout = new QHBoxLayout();
  insertCodeButton = new QPushButton(tr("Insert Code"), this);
  insertCodeButton->setToolTip(tr("Insert the generated code into the editor"));
  insertCodeButton->setEnabled(false);

  copyCodeButton = new QPushButton(tr("Copy Code"), this);
  copyCodeButton->setToolTip(tr("Copy the generated code to clipboard"));
  copyCodeButton->setEnabled(false);

  codeActionsLayout->addWidget(insertCodeButton);
  codeActionsLayout->addWidget(copyCodeButton);
  codeActionsLayout->addStretch();
  mainLayout->addLayout(codeActionsLayout);

  // Input area
  auto *inputLayout = new QHBoxLayout();
  inputField = new QLineEdit(this);
  inputField->setPlaceholderText(tr("Describe your 3D model..."));
  inputField->setStyleSheet(
    "QLineEdit {"
    "  background-color: #252526;"
    "  color: #d4d4d4;"
    "  border: 1px solid #3c3c3c;"
    "  border-radius: 4px;"
    "  padding: 8px;"
    "  font-size: 13px;"
    "}"
    "QLineEdit:focus {"
    "  border-color: #007acc;"
    "}"
  );

  sendButton = new QPushButton(tr("Send"), this);
  sendButton->setStyleSheet(
    "QPushButton {"
    "  background-color: #0e639c;"
    "  color: white;"
    "  border: none;"
    "  border-radius: 4px;"
    "  padding: 8px 16px;"
    "  font-weight: bold;"
    "}"
    "QPushButton:hover {"
    "  background-color: #1177bb;"
    "}"
    "QPushButton:pressed {"
    "  background-color: #0d5a8c;"
    "}"
    "QPushButton:disabled {"
    "  background-color: #3c3c3c;"
    "  color: #808080;"
    "}"
  );

  inputLayout->addWidget(inputField, 1);
  inputLayout->addWidget(sendButton);
  mainLayout->addLayout(inputLayout);

  // Status and clear
  auto *bottomLayout = new QHBoxLayout();
  statusLabel = new QLabel(this);
  statusLabel->setStyleSheet("color: #808080; font-size: 11px;");

  clearButton = new QPushButton(tr("Clear Chat"), this);
  clearButton->setFlat(true);
  clearButton->setStyleSheet("color: #808080; font-size: 11px;");

  bottomLayout->addWidget(statusLabel, 1);
  bottomLayout->addWidget(clearButton);
  mainLayout->addLayout(bottomLayout);

  // Connections
  connect(sendButton, &QPushButton::clicked, this, &AIAssistant::onSendButtonClicked);
  connect(inputField, &QLineEdit::returnPressed, this, &AIAssistant::onSendButtonClicked);
  connect(clearButton, &QPushButton::clicked, this, &AIAssistant::clearChat);
  connect(insertCodeButton, &QPushButton::clicked, this, &AIAssistant::onInsertCodeClicked);
  connect(copyCodeButton, &QPushButton::clicked, this, &AIAssistant::onCopyCodeClicked);
  connect(modelSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
          [this](int) { currentModel = modelSelector->currentData().toString(); saveSettings(); });
}

void AIAssistant::setEditor(EditorInterface *editor)
{
  activeEditor = editor;
}

void AIAssistant::setApiKey(const QString& key)
{
  apiKey = key;
  saveSettings();
}

QString AIAssistant::getApiKey() const
{
  return apiKey;
}

void AIAssistant::setModel(const QString& model)
{
  currentModel = model;
  int index = modelSelector->findData(model);
  if (index >= 0) {
    modelSelector->setCurrentIndex(index);
  }
  saveSettings();
}

QString AIAssistant::getModel() const
{
  return currentModel.isEmpty() ? DEFAULT_MODEL : currentModel;
}

void AIAssistant::loadSettings()
{
  QSettings settings;
  settings.beginGroup("AIAssistant");
  apiKey = settings.value("apiKey", "").toString();
  currentModel = settings.value("model", DEFAULT_MODEL).toString();
  settings.endGroup();

  int index = modelSelector->findData(currentModel);
  if (index >= 0) {
    modelSelector->setCurrentIndex(index);
  }
}

void AIAssistant::saveSettings()
{
  QSettings settings;
  settings.beginGroup("AIAssistant");
  settings.setValue("apiKey", apiKey);
  settings.setValue("model", currentModel);
  settings.endGroup();
}

void AIAssistant::applySettings()
{
  loadSettings();
}

QString AIAssistant::buildSystemPrompt() const
{
  return QString(
    "You are an expert OpenSCAD programmer and 3D modeling assistant. Your task is to help users "
    "create 3D models by generating OpenSCAD code.\n\n"
    "Guidelines:\n"
    "1. Always respond with valid, working OpenSCAD code\n"
    "2. Include helpful comments in the code explaining what each section does\n"
    "3. Use parameterized designs when appropriate (variables at the top for easy customization)\n"
    "4. Follow OpenSCAD best practices and conventions\n"
    "5. If the user's request is unclear, ask clarifying questions\n"
    "6. When generating code, wrap it in a code block with ```openscad and ```\n"
    "7. Provide brief explanations of the design choices you made\n"
    "8. Consider printability (wall thickness, overhangs, support requirements) when relevant\n\n"
    "OpenSCAD Capabilities:\n"
    "- 2D primitives: circle, square, polygon, text\n"
    "- 3D primitives: cube, sphere, cylinder, polyhedron\n"
    "- Transformations: translate, rotate, scale, mirror, multmatrix\n"
    "- Boolean operations: union, difference, intersection\n"
    "- Extrusions: linear_extrude, rotate_extrude\n"
    "- Modules and functions for reusable code\n"
    "- For loops and conditionals\n"
    "- Mathematical operations\n\n"
    "Always strive to create elegant, efficient, and well-documented code."
  );
}

void AIAssistant::onSendButtonClicked()
{
  sendMessage();
}

void AIAssistant::sendMessage()
{
  QString message = inputField->text().trimmed();
  if (message.isEmpty() || isLoading) {
    return;
  }

  if (apiKey.isEmpty()) {
    QMessageBox::warning(this, tr("API Key Required"),
      tr("Please set your OpenAI API key in Edit > Preferences > AI Assistant."));
    return;
  }

  // Add user message to chat
  addMessage(message, true);
  inputField->clear();

  // Add to conversation history
  conversationHistory.append("User: " + message);

  setLoading(true);

  // Build messages array
  QJsonArray messages;

  // System message
  QJsonObject systemMsg;
  systemMsg["role"] = "system";
  systemMsg["content"] = buildSystemPrompt();
  messages.append(systemMsg);

  // Add recent conversation history (last 10 exchanges)
  int startIdx = qMax(0, conversationHistory.size() - 20);
  for (int i = startIdx; i < conversationHistory.size(); ++i) {
    const QString& entry = conversationHistory[i];
    QJsonObject msg;
    if (entry.startsWith("User: ")) {
      msg["role"] = "user";
      msg["content"] = entry.mid(6);
    } else if (entry.startsWith("Assistant: ")) {
      msg["role"] = "assistant";
      msg["content"] = entry.mid(11);
    }
    if (!msg.isEmpty()) {
      messages.append(msg);
    }
  }

  // Build request
  QJsonObject requestBody;
  requestBody["model"] = getModel();
  requestBody["messages"] = messages;
  requestBody["temperature"] = 0.7;
  requestBody["max_tokens"] = 4096;

  QJsonDocument doc(requestBody);
  QByteArray data = doc.toJson();

  // Send request
  QNetworkRequest request(QUrl(OPENAI_API_URL));
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  request.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());

  networkManager->post(request, data);
}

void AIAssistant::onNetworkReply(QNetworkReply *reply)
{
  setLoading(false);

  if (reply->error() != QNetworkReply::NoError) {
    QString errorMsg = reply->errorString();

    // Try to parse error from response body
    QByteArray responseData = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(responseData);
    if (doc.isObject()) {
      QJsonObject obj = doc.object();
      if (obj.contains("error")) {
        QJsonObject error = obj["error"].toObject();
        if (error.contains("message")) {
          errorMsg = error["message"].toString();
        }
      }
    }

    addMessage(tr("Error: %1").arg(errorMsg), false);
    reply->deleteLater();
    return;
  }

  QByteArray responseData = reply->readAll();
  QJsonDocument doc = QJsonDocument::fromJson(responseData);
  QJsonObject obj = doc.object();

  if (obj.contains("choices")) {
    QJsonArray choices = obj["choices"].toArray();
    if (!choices.isEmpty()) {
      QJsonObject choice = choices[0].toObject();
      QJsonObject message = choice["message"].toObject();
      QString content = message["content"].toString();

      // Add to conversation history
      conversationHistory.append("Assistant: " + content);

      // Extract code and display
      QString code = extractCodeFromResponse(content);
      if (!code.isEmpty()) {
        lastGeneratedCode = code;
        insertCodeButton->setEnabled(true);
        copyCodeButton->setEnabled(true);
      }

      addMessage(content, false);

      // If there's code, also show it in a special format
      if (!code.isEmpty()) {
        addCodeBlock(code);
      }
    }
  }

  reply->deleteLater();
}

QString AIAssistant::extractCodeFromResponse(const QString& response)
{
  // Extract code from markdown code blocks
  QRegularExpression codeBlockRegex("```(?:openscad|scad)?\\n([\\s\\S]*?)```");
  QRegularExpressionMatchIterator it = codeBlockRegex.globalMatch(response);

  QStringList codeBlocks;
  while (it.hasNext()) {
    QRegularExpressionMatch match = it.next();
    codeBlocks.append(match.captured(1).trimmed());
  }

  return codeBlocks.join("\n\n");
}

void AIAssistant::addMessage(const QString& message, bool isUser)
{
  QString html;
  QString bgColor = isUser ? "#264f78" : "#2d2d2d";
  QString label = isUser ? tr("You") : tr("AI");
  QString labelColor = isUser ? "#569cd6" : "#4ec9b0";

  // Remove code blocks for display (we'll show them separately)
  QString displayMessage = message;
  displayMessage.replace(QRegularExpression("```(?:openscad|scad)?\\n[\\s\\S]*?```"), "[Code block - see below]");

  // Convert newlines to <br>
  displayMessage = displayMessage.toHtmlEscaped().replace("\n", "<br>");

  html = QString(
    "<div style='background-color: %1; padding: 10px; margin: 5px 0; border-radius: 6px;'>"
    "<span style='color: %2; font-weight: bold;'>%3:</span><br>"
    "<span style='color: #d4d4d4;'>%4</span>"
    "</div>"
  ).arg(bgColor, labelColor, label, displayMessage);

  chatHistory->append(html);

  // Scroll to bottom
  QScrollBar *scrollBar = chatHistory->verticalScrollBar();
  scrollBar->setValue(scrollBar->maximum());
}

void AIAssistant::addCodeBlock(const QString& code)
{
  QString escapedCode = code.toHtmlEscaped().replace("\n", "<br>").replace(" ", "&nbsp;");

  QString html = QString(
    "<div style='background-color: #1e1e1e; border: 1px solid #4ec9b0; padding: 10px; margin: 5px 0; border-radius: 6px;'>"
    "<span style='color: #4ec9b0; font-weight: bold;'>Generated OpenSCAD Code:</span><br><br>"
    "<code style='color: #ce9178; font-family: Consolas, Monaco, monospace;'>%1</code>"
    "</div>"
  ).arg(escapedCode);

  chatHistory->append(html);

  // Scroll to bottom
  QScrollBar *scrollBar = chatHistory->verticalScrollBar();
  scrollBar->setValue(scrollBar->maximum());
}

void AIAssistant::onInsertCodeClicked()
{
  if (lastGeneratedCode.isEmpty()) {
    return;
  }

  if (activeEditor) {
    // Insert at cursor or replace selection
    activeEditor->replaceSelectedText(lastGeneratedCode);
    statusLabel->setText(tr("Code inserted into editor"));
  } else {
    emit insertCodeRequested(lastGeneratedCode);
    statusLabel->setText(tr("Code ready to insert"));
  }
}

void AIAssistant::onCopyCodeClicked()
{
  if (lastGeneratedCode.isEmpty()) {
    return;
  }

  QClipboard *clipboard = QApplication::clipboard();
  clipboard->setText(lastGeneratedCode);
  statusLabel->setText(tr("Code copied to clipboard"));
}

void AIAssistant::clearChat()
{
  chatHistory->clear();
  conversationHistory.clear();
  lastGeneratedCode.clear();
  insertCodeButton->setEnabled(false);
  copyCodeButton->setEnabled(false);
  statusLabel->clear();

  // Re-add welcome message
  addMessage(tr("Chat cleared. Describe a 3D model to generate OpenSCAD code."), false);
}

void AIAssistant::setLoading(bool loading)
{
  isLoading = loading;
  sendButton->setEnabled(!loading);
  inputField->setEnabled(!loading);

  if (loading) {
    statusLabel->setText(tr("Generating code..."));
    sendButton->setText(tr("..."));
  } else {
    statusLabel->clear();
    sendButton->setText(tr("Send"));
  }
}
