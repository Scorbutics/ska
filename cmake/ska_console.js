// The development console of a ska game in a web page (Core/Dev/DevConsole : the same commands and answers as its socket,
// tools/ska-console). Put before the game's code by ska_web_executable (--pre-js).
//
// In the browser's console : await ska.eval("Map.name()"), ska.run("tools/agent/state.miniska"), ska.shot() (its picture :
// the answer's "url"), ska.press("Return", 5), ska.pause(), ska.step(10), ska.resume(), ska.speed(30), ska.ping() ;
// ska.console(command, ...arguments) for any command. Each gives a Promise of the answer : { ok, value | error, frames, ... }.
//
// A page opened with ?SKA_RELAY (or ?SKA_RELAY=<address of the relay>) joins the relay of tools/web/ska_relay.py (served with
// the page by tools/web/serve.sh) : a device with no console of its own (a phone) is driven from a terminal
// (tools/ska-console --device <name> ...), and its log is sent there.
(function () {
	const pending = new Map();
	let nextId = 1;
	Module.skaConsoleAnswer = (id, json) => {
		const resolve = pending.get(id);
		if (resolve) {
			pending.delete(id);
			resolve(JSON.parse(json));
		}
	};
	const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
	// (Ready once the runtime is : the page's own hook kept)
	let ready = false;
	const initialized = Module.onRuntimeInitialized;
	Module.onRuntimeInitialized = function () {
		ready = true;
		if (initialized) return initialized.apply(this, arguments);
	};
	const base64 = (bytes) => {
		let text = "";
		for (let i = 0; i < bytes.length; i += 0x8000) text += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
		return btoa(text);
	};

	// One request : one line, its fields by tabs, the new lines of the code as \x1f (as tools/ska-console sends them)
	async function request(command, ...args) {
		while (!ready) await sleep(100);
		let fields = args.map((a) => String(a).replace(/\t/g, " ").replace(/\n/g, "\x1f"));
		if (command === "shot") {
			// (In the page's file system, read back into the answer)
			const name = (fields[0] || "shot").replace(/[^A-Za-z0-9_.-]/g, "_");
			fields = ["/tmp/" + (name.endsWith(".png") ? name : name + ".png")];
		}
		const id = nextId++;
		const answer = new Promise((resolve) => pending.set(id, resolve));
		Module.ccall("ska_console_request", null, ["number", "string"], [id, [command, ...fields].join("\t")]);
		const reply = await answer;
		if (command === "shot" && reply.ok) {
			reply.png = base64(Module.FS.readFile(reply.path));
			reply.url = "data:image/png;base64," + reply.png;
			Module.FS.unlink(reply.path);
		}
		return reply;
	}

	const ska = globalThis.ska || (globalThis.ska = {});
	ska.console = request;
	ska.eval = (code) => request("eval", code);
	ska.run = (file, ...args) => request("run", file, ...args);
	ska.shot = (name) => request("shot", name || "shot");
	ska.press = (key, steps) => request("press", key, steps || 1);
	ska.pause = () => request("pause");
	ska.resume = () => request("resume");
	ska.step = (steps) => request("step", steps || 1);
	ska.speed = (speed) => request("speed", speed || 1);
	ska.ping = () => request("ping");

	// The relay : its address (?SKA_RELAY alone : the server of the page), this device's name (kept in the browser)
	const params = new URLSearchParams(location.search);
	if (!params.has("SKA_RELAY")) return;
	const relay = (params.get("SKA_RELAY") || location.origin).replace(/\/$/, "");
	let device = params.get("SKA_DEVICE") || localStorage.getItem("skaDevice");
	if (!device) {
		const agent = navigator.userAgent;
		const kind = /iPhone|iPad/.test(agent) ? "ios" : /Android/.test(agent) ? "android" : /Mac/.test(agent) ? "mac" : /Windows/.test(agent) ? "windows" : "linux";
		device = kind + "-" + Math.random().toString(36).slice(2, 6);
	}
	localStorage.setItem("skaDevice", device);
	const query = "device=" + encodeURIComponent(device);
	ska.device = device;

	// The log : every line printed, sent by batches
	let lines = [];
	for (const name of ["print", "printErr"]) {
		const before = Module[name] || ((text) => console.log(text));
		Module[name] = (text) => {
			lines.push(String(text).replace(/\x1b\[[0-9;]*m/g, ""));
			before(text);
		};
	}
	window.addEventListener("error", (event) => lines.push("[page error] " + event.message));
	setInterval(() => {
		if (!lines.length) return;
		const body = lines.join("\n");
		lines = [];
		fetch(relay + "/relay/log?" + query, { method: "POST", body }).catch(() => {});
	}, 1000);

	// The requests of the terminal : asked for again and again (each waits there a while), answered one by one
	(async function serve() {
		const agent = "&agent=" + encodeURIComponent(navigator.userAgent);
		for (;;) {
			let order = null;
			try {
				const response = await fetch(relay + "/relay/next?" + query + agent);
				if (response.status === 200) order = await response.json();
			} catch (e) {
				await sleep(3000);
				continue;
			}
			if (!order) continue;
			let reply;
			try {
				reply = await request(order.command, ...(order.args || []));
			} catch (e) {
				reply = { ok: false, error: String(e) };
			}
			delete reply.url;
			await fetch(relay + "/relay/answer?" + query + "&id=" + order.id, { method: "POST", body: JSON.stringify(reply) }).catch(() => {});
		}
	})();
	console.log("ska : relay " + relay + ", this device : " + device);
})();
