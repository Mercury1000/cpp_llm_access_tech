/**
 * api.js - 后端接口封装
 * 服务器提供:会话列表/模型列表/创建会话/历史消息/流式发送/删除会话
 * 注意:流式响应为标准 SSE 格式,data 字段为 UTF-8 纯文本(非 JSON),
 *       使用 fetch + ReadableStream + TextDecoder(stream 模式)正确处理中文多字节边界
 */
(function (global) {
  'use strict';

  // 页面由同一服务器托管,使用相对路径即可
  var BASE = '';

  function buildUrl(path) {
    return BASE + path;
  }

  async function request(method, path, body) {
    var options = {
      method: method,
      headers: { 'Content-Type': 'application/json' }
    };
    if (body !== undefined) {
      options.body = JSON.stringify(body);
    }
    var resp = await fetch(buildUrl(path), options);
    var json = null;
    try {
      json = await resp.json();
    } catch (e) {
      // 非 JSON 响应
    }
    if (!resp.ok) {
      var msg = (json && json.message) ? json.message : ('请求失败 (' + resp.status + ')');
      throw new Error(msg);
    }
    return json;
  }

  var ChatAPI = {
    /** 获取会话列表 */
    getSessions: function () {
      return request('GET', '/api/sessions');
    },

    /** 获取可用模型列表 */
    getModels: function () {
      return request('GET', '/api/models');
    },

    /** 创建会话 */
    createSession: function (model) {
      return request('POST', '/api/session', { model: model });
    },

    /** 获取会话历史消息 */
    getHistory: function (sessionId) {
      return request('GET', '/api/session/' + encodeURIComponent(sessionId) + '/history');
    },

    /** 删除会话 */
    deleteSession: function (sessionId) {
      return request('DELETE', '/api/session/' + encodeURIComponent(sessionId));
    },

    /**
     * 发送消息 - 流式响应 (SSE)
     * @param {string} sessionId 会话id
     * @param {string} message 消息内容
     * @param {string} reasoningEffort 推理等级(空/low/medium/high)
     * @param {function(string):void} onDelta 收到增量文本回调
     * @param {function():void} onDone 流结束回调
     * @param {function(string):void} onError 错误回调
     * @returns {function():void} abort 中止函数
     */
    sendMessageStream: function (sessionId, message, reasoningEffort, onDelta, onDone, onError) {
      var controller = new AbortController();

      var body = {
        session_id: sessionId,
        message: message,
        reasoning_effort: reasoningEffort || ''
      };

      fetch(buildUrl('/api/message/async'), {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
        signal: controller.signal
      }).then(function (resp) {
        if (!resp.ok) {
          return resp.json().catch(function () { return null; }).then(function (json) {
            var msg = (json && json.message) ? json.message : ('请求失败 (' + resp.status + ')');
            throw new Error(msg);
          });
        }
        var reader = resp.body.getReader();
        // stream: true 保证多字节字符(中文)跨 chunk 边界时正确解码
        var decoder = new TextDecoder('utf-8', { stream: true });
        var buffer = '';
        var finished = false;

        function pump() {
          return reader.read().then(function (result) {
            if (result.done) {
              // 冲刷解码器中剩余字节
              var tail = decoder.decode(new Uint8Array(0), { stream: false });
              if (tail) buffer += tail;
              processBuffer(true);
              if (!finished) {
                finished = true;
                onDone();
              }
              return;
            }
            buffer += decoder.decode(result.value, { stream: true });
            processBuffer(false);
            return pump();
          });
        }

        // 按 SSE 事件帧(\n\n 分隔)解析
        function processBuffer(flush) {
          var sepIndex;
          while ((sepIndex = buffer.indexOf('\n\n')) !== -1) {
            var frame = buffer.slice(0, sepIndex);
            buffer = buffer.slice(sepIndex + 2);
            handleFrame(frame);
            if (finished) return;
          }
          // 流结束且缓冲区还有残留数据,作为最后一帧处理
          if (flush && buffer.trim() !== '') {
            handleFrame(buffer);
            buffer = '';
          }
        }

        function handleFrame(frame) {
          // 一个事件帧可能包含 event: 与多行 data:,按 SSE 规范解析
          var eventName = 'message';
          var dataLines = [];
          frame.split('\n').forEach(function (line) {
            if (line.indexOf('event: ') === 0) {
              eventName = line.slice(7).trim();
            } else if (line.indexOf('data: ') === 0) {
              dataLines.push(line.slice(6));
            } else if (line.indexOf('data:') === 0) {
              dataLines.push(line.slice(5));
            }
          });
          if (dataLines.length === 0) return;
          var data = dataLines.join('\n');

          if (data === '[DONE]') {
            finished = true;
            onDone();
            return;
          }
          // 后端 data 为 JSON 字符串(经 Json::valueToQuotedString 转义,中文为 \uXXXX),
          // 用 JSON.parse 还原为原文;解析失败时按纯文本兜底
          var text = data;
          try {
            text = JSON.parse(data);
          } catch (e) {
            text = data;
          }
          if (text !== '') {
            // eventName === 'reasoning' 表示思考链内容,其余为正文
            onDelta(text, eventName === 'reasoning');
          }
        }

        return pump();
      }).catch(function (err) {
        if (err.name === 'AbortError') return; // 用户主动中止
        onError(err.message || '网络请求失败');
      });

      return function abort() {
        controller.abort();
      };
    }
  };

  global.ChatAPI = ChatAPI;
})(window);
