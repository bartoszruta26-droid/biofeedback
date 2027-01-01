/**
 * Biofeedback WebUI API client.
 *
 * Same-origin by default. This module deliberately contains no simulated data:
 * unavailable endpoints reject with ApiError and callers must render that state.
 */
(function (root) {
  "use strict";

  class ApiError extends Error {
    constructor(message, status, payload, code) {
      super(message);
      this.name = "ApiError";
      this.status = status || 0;
      this.payload = payload ?? null;
      if (code) this.code = code;
    }
  }

  function createApiClient(options) {
    const apiBaseMeta = root.document && root.document.querySelector
      ? root.document.querySelector('meta[name="biofeedback-api-base"]')
      : null;
    const config = Object.assign({
      baseUrl: apiBaseMeta ? apiBaseMeta.content : "",
      fetchImpl: root.fetch ? root.fetch.bind(root) : null,
      WebSocketImpl: root.WebSocket || null,
      requestTimeoutMs: 8000,
      accessToken: null
    }, options || {});

    function url(path) {
      // Only normalize the join boundary; keep the configured prefix intact.
      const base = config.baseUrl;
      let end = base.length;
      while (end > 0 && base[end - 1] === "/") end -= 1;
      return base.slice(0, end) + path;
    }

    async function request(path, init, requireCompleteList = false) {
      if (!config.fetchImpl) throw new ApiError("Fetch API is unavailable", 0);
      const controller = typeof AbortController !== "undefined" ? new AbortController() : null;
      const callerSignal = init?.signal;
      const forwardAbort = () => controller?.abort();
      let deadlineReached = false;
      if (controller && callerSignal) {
        if (callerSignal.aborted) forwardAbort();
        else callerSignal.addEventListener("abort", forwardAbort, { once: true });
      }
      const timeout = controller ? setTimeout(() => {
        if (controller.signal.aborted) return;
        deadlineReached = true;
        controller.abort();
      }, config.requestTimeoutMs) : null;
      const requestInit = Object.assign({}, init || {});
      requestInit.headers = Object.assign({}, requestInit.headers || {});
      // HTTP field names are case-insensitive, even in a plain object.
      if (!Object.keys(requestInit.headers).some((name) => name.toLowerCase() === "accept")) {
        requestInit.headers.Accept = "application/json";
      }
      if (config.accessToken && path !== "/api/v1/auth/login") {
        requestInit.headers.Authorization = "Bearer " + config.accessToken;
      }
      if (controller) requestInit.signal = controller.signal;
      try {
        const response = await config.fetchImpl(url(path), requestInit);
        let text;
        try {
          text = await response.text();
        } catch (error) {
          // A failed body does not erase a known write rejection or server error.
          const status = response.status;
          const preserveStatus = status === 409 || status === 412 || status === 422 ||
            (status >= 500 && status < 600);
          if (!response.ok && preserveStatus &&
              !controller?.signal.aborted && !callerSignal?.aborted && error?.name !== "AbortError") {
            throw new ApiError("API request failed", response.status);
          }
          throw error;
        }
        if (deadlineReached) {
          // A transport may fulfill despite abort; a late receipt cannot confirm a write.
          throw new ApiError("API request timed out", 0, null, "REQUEST_TIMEOUT");
        }
        let payload = null;
        if (text) {
          try { payload = JSON.parse(text); }
          catch (_) {
            // A gateway can return HTML instead of the application's JSON error envelope.
            // Preserve the HTTP failure without surfacing the upstream response body.
            if (!response.ok && response.status >= 500 && response.status < 600) {
              throw new ApiError("API request failed", response.status);
            }
            if (!response.ok && response.status === 413) {
              throw new ApiError("Request body is too large", response.status);
            }
            throw new ApiError("API returned invalid JSON", response.status);
          }
        }
        // Some adapters can fulfill despite a caller cancellation.
        if (response.ok && callerSignal?.aborted) throw new ApiError("API is unavailable", 0);
        if (!response.ok) {
          if (response.status === 401 && path !== "/api/v1/auth/login") config.accessToken = null;
          const detail = payload?.message;
          const fallback = response.status === 413 ? "Request body is too large" : "API request failed";
          const message = typeof detail === "string" && detail.trim() ? detail : fallback;
          throw new ApiError(message, response.status, payload);
        }
        if (requireCompleteList && response.status === 206) {
          throw new ApiError("API returned a partial resource list", 206);
        }
        return payload;
      } catch (error) {
        if (error instanceof ApiError) throw error;
        const timedOut = deadlineReached && error?.name === "AbortError";
        const message = timedOut ? "API request timed out" : "API is unavailable";
        throw new ApiError(message, 0, { cause: error && error.message }, timedOut ? "REQUEST_TIMEOUT" : undefined);
      } finally {
        if (timeout !== null) clearTimeout(timeout);
        if (controller && callerSignal) callerSignal.removeEventListener("abort", forwardAbort);
      }
    }

    function jsonRequest(method, body) {
      return { method, headers: { Accept: "application/json", "Content-Type": "application/json" }, body: JSON.stringify(body || {}) };
    }

    const resourceCollections = new Set([
      "patients", "measurements", "training-sessions", "training-results",
      "game-sessions", "game-results"
    ]);
    function resourcePath(collection, id) {
      if (!resourceCollections.has(collection)) throw new ApiError("Unsupported resource collection", 400);
      const base = "/api/v1/" + collection;
      return id === undefined || id === null
        ? base
        : base + "/" + encodeURIComponent(String(id));
    }
    function itemPath(collection, id) {
      if (id === undefined || id === null || (typeof id === "string" && !id.trim())) {
        throw new ApiError("Resource identifier is required", 400);
      }
      if (typeof id !== "string" && !Number.isSafeInteger(id)) {
        throw new ApiError("Resource identifier must be text or a safe integer", 400);
      }
      return resourcePath(collection, id);
    }
    function listResources(collection) {
      return request(resourcePath(collection), undefined, true);
    }
    function getResource(collection, id) {
      return request(itemPath(collection, id));
    }
    function createResource(collection, record) {
      return request(resourcePath(collection), jsonRequest("POST", record));
    }
    function updateResource(collection, id, expectedVersion, record) {
      return request(itemPath(collection, id), jsonRequest("PUT", {
        expected_version: expectedVersion, record
      }));
    }
    function deleteResource(collection, id, expectedVersion) {
      return request(itemPath(collection, id), jsonRequest("DELETE", {
        expected_version: expectedVersion
      }));
    }

    function subscribe(path, onMessage, onState) {
      if (!config.WebSocketImpl) {
        const error = new ApiError("WebSocket is unavailable", 0);
        if (onState) onState({ state: "unavailable", error });
        return { close: function () {} };
      }
      const base = config.baseUrl || (root.location ? root.location.origin : "");
      let socket;
      try {
        const socketUrl = new URL(path, base || "http://localhost");
        socketUrl.protocol = socketUrl.protocol === "https:" ? "wss:" : "ws:";
        socket = new config.WebSocketImpl(socketUrl.toString());
      } catch (_) {
        const error = new ApiError("WebSocket could not be started", 0);
        onState?.({ state: "unavailable", error });
        return { close: function () {} };
      }
      let closed = false;
      socket.addEventListener("open", () => {
        if (!closed) onState?.({ state: "connected" });
      });
      socket.addEventListener("message", (event) => {
        if (closed) return;
        let payload;
        try { payload = JSON.parse(event.data); }
        catch (error) {
          onState?.({ state: "invalid-message", error });
          return;
        }
        const reportHandlerError = (error) => {
          if (!closed) onState?.({ state: "handler-error", error });
        };
        try {
          const outcome = onMessage(payload);
          if (outcome && typeof outcome.then === "function") {
            Promise.resolve(outcome).catch(reportHandlerError);
          }
        } catch (error) {
          reportHandlerError(error);
        }
      });
      socket.addEventListener("error", () => {
        if (!closed) onState?.({ state: "error" });
      });
      socket.addEventListener("close", (event) => {
        closed = true;
        onState?.({ state: "disconnected", code: event.code });
      });
      return { close: () => {
        if (closed) return;
        closed = true;
        socket.close();
      } };
    }

    return Object.freeze({
      request,
      login: async (username, password) => {
        config.accessToken = null;
        const result = await request("/api/v1/auth/login", jsonRequest("POST", { username, password }));
        if (!result || typeof result.access_token !== "string" || !/^[0-9a-fA-F]{64}$/.test(result.access_token)) {
          throw new ApiError("API login response did not contain an access token", 0, result);
        }
        config.accessToken = result.access_token;
        return result;
      },
      logout: async () => {
        try { return await request("/api/v1/auth/logout", jsonRequest("POST")); }
        finally { config.accessToken = null; }
      },
      getCurrentUser: () => request("/api/v1/auth/me"),
      getStatus: () => request("/api/v1/status"),
      getDevices: () => request("/api/v1/devices"),
      connectDevice: (id) => request("/api/v1/devices/" + encodeURIComponent(id) + "/connect", jsonRequest("POST")),
      disconnectDevice: (id) => request("/api/v1/devices/" + encodeURIComponent(id) + "/disconnect", jsonRequest("POST")),
      listResources,
      getResource,
      createResource,
      updateResource,
      deleteResource,
      getSessions: () => listResources("measurements"),
      createSession: (data) => createResource("measurements", data),
      getPatients: () => listResources("patients"),
      getPatient: (id) => getResource("patients", id),
      createPatient: (record) => createResource("patients", record),
      updatePatient: (id, version, record) => updateResource("patients", id, version, record),
      deletePatient: (id, version) => deleteResource("patients", id, version),
      getTrainingSessions: () => listResources("training-sessions"),
      createTrainingSession: (record) => createResource("training-sessions", record),
      getTrainingResults: () => listResources("training-results"),
      createTrainingResult: (record) => createResource("training-results", record),
      getGameSessions: () => listResources("game-sessions"),
      createGameSession: (record) => createResource("game-sessions", record),
      getGameResults: () => listResources("game-results"),
      createGameResult: (record) => createResource("game-results", record),
      subscribeMeasurements: (onMessage, onState) => subscribe("/ws/measurements", onMessage, onState),
      subscribeEvents: (onMessage, onState) => subscribe("/ws/events", onMessage, onState)
    });
  }

  const exported = { ApiError, createApiClient };
  if (typeof module !== "undefined" && module.exports) module.exports = exported;
  root.BiofeedbackApi = exported;
})(typeof globalThis !== "undefined" ? globalThis : this);
