/**
 * app.js - 页面交互逻辑
 * 功能:会话列表管理、模型选择创建会话、历史消息加载、流式对话(可中断)、删除会话
 * 头像:用户使用默认头像,助手使用对应模型 logo
 */
(function () {
  'use strict';

  // ============ 状态 ============
  var state = {
    sessions: [],          // 会话列表
    models: [],            // 可用模型列表
    currentSessionId: null,
    currentModel: '',      // 当前会话使用的模型
    selectedModel: null,   // 弹窗中选中的模型
    pendingDeleteId: null, // 待删除的会话id
    isStreaming: false,    // 是否正在流式接收
    abortStream: null      // 中止流式的函数
  };

  // ============ DOM 引用 ============
  var $ = function (id) { return document.getElementById(id); };
  var sessionListEl = $('session-list');
  var sidebarEl = $('sidebar');
  var sidebarMask = $('sidebar-mask');
  var welcomeView = $('welcome-view');
  var chatView = $('chat-view');
  var chatMessagesEl = $('chat-messages');
  var mainTitleEl = $('main-title');
  var messageInput = $('message-input');
  var btnSend = $('btn-send');
  var charCountEl = $('char-count');
  var reasoningSelect = $('reasoning-select');
  var modelModal = $('model-modal');
  var modelGridEl = $('model-grid');
  var deleteModal = $('delete-modal');
  var toastEl = createToast();

  var MAX_INPUT_LEN = 2000;

  // ============ 模型头像 ============
  // SVG 图标
  var ICON_USER =
    '<svg width="19" height="19" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M20 21v-2a4 4 0 0 0-4-4H8a4 4 0 0 0-4 4v2"></path><circle cx="12" cy="7" r="4"></circle></svg>';
  var ICON_GEMINI =
    '<svg width="19" height="19" viewBox="0 0 24 24" fill="currentColor"><path d="M12 2l2.4 7.6L22 12l-7.6 2.4L12 22l-2.4-7.6L2 12l7.6-2.4z"></path></svg>';
  var ICON_CHIP =
    '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="4" width="16" height="16" rx="2"></rect><rect x="9" y="9" width="6" height="6"></rect><line x1="9" y1="1" x2="9" y2="4"></line><line x1="15" y1="1" x2="15" y2="4"></line><line x1="9" y1="20" x2="9" y2="23"></line><line x1="15" y1="20" x2="15" y2="23"></line><line x1="20" y1="9" x2="23" y2="9"></line><line x1="20" y1="14" x2="23" y2="14"></line><line x1="1" y1="9" x2="4" y2="9"></line><line x1="1" y1="14" x2="4" y2="14"></line></svg>';

  /**
   * 根据模型名返回头像信息 { cls, html }
   * deepseek-chat -> DeepSeek logo; gpt -> GPT logo; gemini -> Gemini 星标;
   * 其他(本地/ollama 模型) -> 芯片图标
   */
  function modelAvatar(modelName) {
    var name = (modelName || '').toLowerCase();
    if (name.indexOf('deepseek-chat') !== -1) {
      return { cls: 'model-deepseek', html: '<span class="avatar-glyph">DS</span>' };
    }
    if (name.indexOf('gpt') !== -1) {
      return { cls: 'model-gpt', html: '<span class="avatar-glyph avatar-glyph-sm">GPT</span>' };
    }
    if (name.indexOf('gemini') !== -1) {
      return { cls: 'model-gemini', html: ICON_GEMINI };
    }
    if (name) {
      return { cls: 'model-ollama', html: ICON_CHIP };
    }
    return { cls: 'model-default', html: ICON_GEMINI };
  }

  function buildAvatarEl(role, modelName) {
    var el = document.createElement('div');
    if (role === 'user') {
      el.className = 'msg-avatar user-avatar';
      el.innerHTML = ICON_USER;
      el.title = '我';
    } else {
      var av = modelAvatar(modelName);
      el.className = 'msg-avatar ' + av.cls;
      el.innerHTML = av.html;
      el.title = modelName || 'AI助手';
    }
    return el;
  }

  // ============ 工具函数 ============
  function createToast() {
    var el = document.createElement('div');
    el.className = 'toast';
    document.body.appendChild(el);
    return el;
  }

  var toastTimer = null;
  function showToast(msg) {
    toastEl.textContent = msg;
    toastEl.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(function () {
      toastEl.classList.remove('show');
    }, 2500);
  }

  // 时间戳(秒)格式化
  function formatTime(ts) {
    if (!ts) return '';
    var d = new Date(ts * 1000);
    var now = new Date();
    var pad = function (n) { return n < 10 ? '0' + n : '' + n; };
    var hm = pad(d.getHours()) + ':' + pad(d.getMinutes());
    if (d.toDateString() === now.toDateString()) {
      return '今天 ' + hm;
    }
    return (d.getMonth() + 1) + '月' + d.getDate() + '日 ' + hm;
  }

  function escapeText(str) {
    var div = document.createElement('div');
    div.textContent = str == null ? '' : String(str);
    return div.innerHTML;
  }

  function scrollToBottom() {
    chatMessagesEl.scrollTop = chatMessagesEl.scrollHeight;
  }

  // 获取/创建消息容器(居中限宽)
  function getChatInner() {
    var inner = chatMessagesEl.querySelector('.chat-inner');
    if (!inner) {
      inner = document.createElement('div');
      inner.className = 'chat-inner';
      chatMessagesEl.appendChild(inner);
    }
    return inner;
  }

  // ============ 会话列表 ============
  async function loadSessions() {
    try {
      var res = await ChatAPI.getSessions();
      state.sessions = (res && res.data) || [];
      renderSessionList();
    } catch (err) {
      showToast('获取会话列表失败：' + err.message);
    }
  }

  function renderSessionList() {
    sessionListEl.innerHTML = '';
    if (state.sessions.length === 0) {
      var empty = document.createElement('div');
      empty.className = 'session-empty';
      empty.textContent = '暂无会话，点击上方"新建对话"，开启您的AI之旅';
      sessionListEl.appendChild(empty);
      return;
    }
    // 按更新时间倒序
    var sorted = state.sessions.slice().sort(function (a, b) {
      return (b.updated_at || 0) - (a.updated_at || 0);
    });
    sorted.forEach(function (s) {
      var item = document.createElement('div');
      item.className = 'session-item' + (s.id === state.currentSessionId ? ' active' : '');
      item.dataset.id = s.id;

      var top = document.createElement('div');
      top.className = 'session-item-top';

      var time = document.createElement('span');
      time.className = 'session-time';
      time.textContent = formatTime(s.updated_at || s.created_at);

      var delBtn = document.createElement('button');
      delBtn.className = 'session-delete-btn';
      delBtn.textContent = '...';
      delBtn.title = '删除会话';
      delBtn.addEventListener('click', function (e) {
        e.stopPropagation();
        state.pendingDeleteId = s.id;
        deleteModal.classList.remove('hidden');
      });

      top.appendChild(time);
      top.appendChild(delBtn);

      var msg = document.createElement('div');
      msg.className = 'session-msg';
      msg.textContent = s.first_user_message || '(新会话)';

      var model = document.createElement('span');
      model.className = 'session-model';
      model.textContent = s.model || '';

      item.appendChild(top);
      item.appendChild(msg);
      item.appendChild(model);

      item.addEventListener('click', function () {
        openSession(s.id);
        closeSidebarOnMobile();
      });

      sessionListEl.appendChild(item);
    });
  }

  // ============ 视图切换 ============
  function showWelcome() {
    state.currentSessionId = null;
    state.currentModel = '';
    mainTitleEl.textContent = 'AI聊天助手';
    welcomeView.classList.remove('hidden');
    chatView.classList.add('hidden');
    renderSessionList();
  }

  function showChat() {
    welcomeView.classList.add('hidden');
    chatView.classList.remove('hidden');
    mainTitleEl.textContent = state.currentModel || 'AI聊天助手';
    renderSessionList();
  }

  // ============ 打开会话/加载历史 ============
  async function openSession(sessionId) {
    if (state.isStreaming) {
      showToast('正在接收回复，请稍候');
      return;
    }
    // 从会话列表中找到对应模型名
    var session = null;
    for (var i = 0; i < state.sessions.length; i++) {
      if (state.sessions[i].id === sessionId) {
        session = state.sessions[i];
        break;
      }
    }
    state.currentSessionId = sessionId;
    state.currentModel = (session && session.model) || '';
    showChat();
    chatMessagesEl.innerHTML = '';
    try {
      var res = await ChatAPI.getHistory(sessionId);
      var messages = (res && res.data) || [];
      if (messages.length === 0) {
        // 空会话引导文案
        var tip = document.createElement('div');
        tip.className = 'chat-empty-tip';
        tip.innerHTML = '新的对话已创建<br>在下方输入框发送消息，开启您的AI之旅';
        getChatInner().appendChild(tip);
      } else {
        messages.forEach(function (m) {
          appendMessage(m.role, m.content, m.timestamp, false);
        });
        scrollToBottom();
      }
    } catch (err) {
      showToast('获取历史消息失败：' + err.message);
    }
  }

  // ============ 消息渲染 ============
  /**
   * 追加一条消息(带头像)
   * @returns 消息气泡元素(流式时需要持续更新)
   */
  function appendMessage(role, content, timestamp, streaming) {
    // 移除空会话引导
    var tip = chatMessagesEl.querySelector('.chat-empty-tip');
    if (tip) tip.remove();

    var inner = getChatInner();
    var row = document.createElement('div');
    row.className = 'msg-row ' + (role === 'user' ? 'user' : 'assistant');

    // 头像
    row.appendChild(buildAvatarEl(role, state.currentModel));

    var body = document.createElement('div');
    body.className = 'msg-body';

    // 模型名称标签(仅助手消息)
    if (role !== 'user' && state.currentModel) {
      var nameEl = document.createElement('div');
      nameEl.className = 'msg-name';
      nameEl.textContent = state.currentModel;
      body.appendChild(nameEl);
    }

    var bubble = document.createElement('div');
    bubble.className = 'msg-bubble';

    if (role === 'user') {
      // 用户消息纯文本展示
      bubble.textContent = content;
    } else {
      // 助手消息按 markdown 渲染
      bubble.innerHTML = MarkdownRenderer.render(content) +
        (streaming ? '<span class="stream-cursor"></span>' : '');
    }

    var time = document.createElement('div');
    time.className = 'msg-time';
    time.textContent = formatTime(timestamp || Math.floor(Date.now() / 1000));

    body.appendChild(bubble);
    body.appendChild(time);
    row.appendChild(body);
    inner.appendChild(row);
    return bubble;
  }

  // ============ 模型选择弹窗 ============
  async function loadModels() {
    try {
      var res = await ChatAPI.getModels();
      state.models = (res && res.data) || [];
      return true;
    } catch (err) {
      showToast('获取模型列表失败：' + err.message);
      return false;
    }
  }

  function renderModelGrid() {
    modelGridEl.innerHTML = '';
    if (state.models.length === 0) {
      var empty = document.createElement('div');
      empty.className = 'session-empty';
      empty.textContent = '暂无可用模型';
      modelGridEl.appendChild(empty);
      return;
    }
    state.models.forEach(function (m) {
      var card = document.createElement('div');
      card.className = 'model-card' + (state.selectedModel === m.name ? ' selected' : '');
      card.dataset.name = m.name;

      var radio = document.createElement('div');
      radio.className = 'model-card-radio';

      var name = document.createElement('div');
      name.className = 'model-card-name';
      name.textContent = m.name;

      var desc = document.createElement('div');
      desc.className = 'model-card-desc';
      desc.textContent = m.desc || '';

      card.appendChild(radio);
      card.appendChild(name);
      card.appendChild(desc);

      card.addEventListener('click', function () {
        state.selectedModel = m.name;
        renderModelGrid();
        $('btn-model-confirm').disabled = false;
      });

      modelGridEl.appendChild(card);
    });
  }

  async function openModelModal() {
    if (state.isStreaming) {
      showToast('正在接收回复，请稍候');
      return;
    }
    var ok = await loadModels();
    if (!ok) return;
    state.selectedModel = null;
    renderModelGrid();
    $('btn-model-confirm').disabled = true;
    modelModal.classList.remove('hidden');
  }

  function closeModelModal() {
    modelModal.classList.add('hidden');
    state.selectedModel = null;
  }

  async function confirmCreateSession() {
    if (!state.selectedModel) return;
    var model = state.selectedModel;
    $('btn-model-confirm').disabled = true;
    try {
      var res = await ChatAPI.createSession(model);
      var data = res && res.data;
      if (!data || !data.session_id) {
        throw new Error((res && res.message) || '创建会话失败');
      }
      closeModelModal();
      // 刷新会话列表并进入新会话
      await loadSessions();
      state.currentSessionId = data.session_id;
      state.currentModel = data.model || model;
      showChat();
      chatMessagesEl.innerHTML = '';
      var tip = document.createElement('div');
      tip.className = 'chat-empty-tip';
      tip.innerHTML = '新的对话已创建（模型：' + escapeText(state.currentModel) + '）<br>在下方输入框发送消息，开启您的AI之旅';
      getChatInner().appendChild(tip);
      messageInput.focus();
      closeSidebarOnMobile();
      showToast('会话创建成功');
    } catch (err) {
      $('btn-model-confirm').disabled = false;
      showToast('创建会话失败：' + err.message);
    }
  }

  // ============ 删除会话 ============
  async function confirmDeleteSession() {
    var id = state.pendingDeleteId;
    if (!id) return;
    $('btn-delete-confirm').disabled = true;
    try {
      await ChatAPI.deleteSession(id);
      deleteModal.classList.add('hidden');
      state.pendingDeleteId = null;
      if (state.currentSessionId === id) {
        showWelcome();
      }
      await loadSessions();
      showToast('会话已删除');
    } catch (err) {
      showToast('删除失败：' + err.message);
    } finally {
      $('btn-delete-confirm').disabled = false;
    }
  }

  // ============ 移动端侧栏 ============
  function closeSidebarOnMobile() {
    sidebarEl.classList.remove('open');
    sidebarMask.classList.add('hidden');
  }

  // ============ 发送消息(流式,可中断) ============
  function updateCharCount() {
    var len = messageInput.value.length;
    charCountEl.textContent = len;
    charCountEl.parentElement.classList.toggle('over', len >= MAX_INPUT_LEN);
  }

  function autoResizeInput() {
    messageInput.style.height = 'auto';
    messageInput.style.height = Math.min(messageInput.scrollHeight, 160) + 'px';
  }

  // 发送中 UI:按钮变"停止",可中断
  function setStreamingUI(streaming) {
    state.isStreaming = streaming;
    btnSend.classList.toggle('streaming', streaming);
    btnSend.querySelector('.icon-send').classList.toggle('hidden', streaming);
    btnSend.querySelector('.icon-stop').classList.toggle('hidden', !streaming);
    btnSend.title = streaming ? '停止生成' : '发送';
    btnSend.disabled = false;
    messageInput.disabled = streaming;
    reasoningSelect.disabled = streaming;
  }

  function stopStreaming() {
    if (state.abortStream) {
      state.abortStream();
      state.abortStream = null;
    }
  }

  async function sendMessage() {
    // 发送中点击按钮 => 中断
    if (state.isStreaming) {
      stopStreaming();
      return;
    }

    var text = messageInput.value.trim();
    if (!text) return;
    if (!state.currentSessionId) {
      showToast('请先创建或选择一个会话');
      return;
    }
    if (text.length > MAX_INPUT_LEN) {
      showToast('消息超过 ' + MAX_INPUT_LEN + ' 字限制');
      return;
    }

    var sessionId = state.currentSessionId;
    var reasoningEffort = reasoningSelect.value; // 自动 => 空字符串

    // 展示用户消息
    appendMessage('user', text, Math.floor(Date.now() / 1000), false);
    messageInput.value = '';
    updateCharCount();
    autoResizeInput();
    scrollToBottom();

    // 创建助手消息占位气泡(流式更新)
    var assistantBubble = appendMessage('assistant', '', Math.floor(Date.now() / 1000), true);
    scrollToBottom();

    setStreamingUI(true);
    var fullText = '';
    var reasoningText = '';
    var thinkingStartAt = 0; // 思考开始时间(首次收到思考片段)
    var thinkingEndAt = 0;   // 思考结束时间(首次收到正文片段)
    var stopped = false;

    // 渲染助手气泡内容(思考链 + 正文 + 打字光标)
    function renderAssistant(finished) {
      var html = '';
      if (reasoningText) {
        // 思考用时(毫秒):正文开始前实时计时,正文开始后固定
        var elapsed = 0;
        if (thinkingEndAt > 0) {
          elapsed = thinkingEndAt - thinkingStartAt;
        } else if (thinkingStartAt > 0) {
          elapsed = Date.now() - thinkingStartAt;
        }
        var sec = Math.max(1, Math.round(elapsed / 1000));
        // 流式中默认展开,结束后收起
        html += '<details class="reasoning-block"' + (finished ? '' : ' open') + '>' +
          '<summary>已思考（用时 ' + sec + ' 秒）</summary>' +
          '<div class="reasoning-content">' + escapeText(reasoningText) + '</div>' +
          '</details>';
      }
      html += MarkdownRenderer.render(fullText);
      // 完成态:思考过程存在但正文为空,大概率是达到 max_tokens 上限被截断
      if (finished && reasoningText && fullText.trim() === '') {
        html += '<div class="max-token-notice">已达最大 token 上限，本次回复被截断（仅生成了思考过程）</div>';
      }
      if (!finished) {
        html += '<span class="stream-cursor"></span>';
      }
      assistantBubble.innerHTML = html || (finished ? '(空回复)' : '');
    }

    var finishCalled = false;
    function finishStream(failed, errMsg) {
      if (finishCalled) return; // 防止中断后回调重复触发
      finishCalled = true;
      if (stopped && !failed) {
        // 用户主动中断:保留已生成内容
        renderAssistant(true);
        if (fullText || reasoningText) {
          var note = document.createElement('div');
          note.className = 'msg-time';
          note.textContent = '（已停止生成）';
          assistantBubble.parentElement.appendChild(note);
        }
      } else if (failed) {
        renderAssistant(true);
        assistantBubble.innerHTML += '<p style="color:#e5484d;">（请求失败：' +
          escapeText(errMsg || '未知错误') + '）</p>';
        showToast('发送失败：' + (errMsg || '未知错误'));
      } else {
        renderAssistant(true);
      }
      setStreamingUI(false);
      state.abortStream = null;
      scrollToBottom();
      loadSessions();
    }

    state.abortStream = ChatAPI.sendMessageStream(
      sessionId,
      text,
      reasoningEffort,
      // onDelta:收到增量文本,累积后整体重新渲染 markdown
      function (delta, isReasoning) {
        if (isReasoning) {
          if (thinkingStartAt === 0) thinkingStartAt = Date.now();
          reasoningText += delta;
        } else {
          if (reasoningText !== '' && thinkingEndAt === 0) thinkingEndAt = Date.now();
          fullText += delta;
        }
        renderAssistant(false);
        scrollToBottom();
      },
      // onDone:流结束
      function () {
        finishStream(false);
      },
      // onError
      function (errMsg) {
        if (stopped) {
          // 主动中断触发的 AbortError 已在 api.js 中忽略,此处为真实错误
          finishStream(false);
          return;
        }
        finishStream(true, errMsg);
      }
    );

    // 标记中断状态:abort 后 onDone/onError 可能仍会回调
    var origAbort = state.abortStream;
    state.abortStream = function () {
      stopped = true;
      origAbort();
      finishStream(false);
    };
  }

  // ============ 事件绑定 ============
  function bindEvents() {
    // 新建对话按钮(左上角 + 欢迎页)
    $('btn-new-chat-sidebar').addEventListener('click', openModelModal);
    $('btn-new-chat-main').addEventListener('click', openModelModal);

    // 移动端菜单
    $('btn-menu').addEventListener('click', function () {
      sidebarEl.classList.add('open');
      sidebarMask.classList.remove('hidden');
    });
    sidebarMask.addEventListener('click', closeSidebarOnMobile);

    // 模型弹窗
    $('btn-model-cancel').addEventListener('click', closeModelModal);
    $('btn-model-confirm').addEventListener('click', confirmCreateSession);
    modelModal.addEventListener('click', function (e) {
      if (e.target === modelModal) closeModelModal();
    });

    // 删除弹窗
    $('btn-delete-cancel').addEventListener('click', function () {
      deleteModal.classList.add('hidden');
      state.pendingDeleteId = null;
    });
    $('btn-delete-confirm').addEventListener('click', confirmDeleteSession);
    deleteModal.addEventListener('click', function (e) {
      if (e.target === deleteModal) {
        deleteModal.classList.add('hidden');
        state.pendingDeleteId = null;
      }
    });

    // 输入框
    messageInput.addEventListener('input', function () {
      updateCharCount();
      autoResizeInput();
    });
    messageInput.addEventListener('keydown', function (e) {
      if (e.key === 'Enter' && !e.shiftKey) {
        e.preventDefault();
        sendMessage();
      }
    });

    // 发送/停止按钮
    btnSend.addEventListener('click', sendMessage);

    // 代码块复制按钮(事件委托)
    MarkdownRenderer.bindCopyButtons(chatMessagesEl);

    // ESC 关闭弹窗/侧栏
    document.addEventListener('keydown', function (e) {
      if (e.key === 'Escape') {
        if (!modelModal.classList.contains('hidden')) closeModelModal();
        if (!deleteModal.classList.contains('hidden')) {
          deleteModal.classList.add('hidden');
          state.pendingDeleteId = null;
        }
        closeSidebarOnMobile();
      }
    });
  }

  // ============ 初始化 ============
  async function init() {
    bindEvents();
    updateCharCount();
    autoResizeInput();
    showWelcome();
    // 页面加载后自动获取会话列表
    await loadSessions();
  }

  document.addEventListener('DOMContentLoaded', init);
})();
