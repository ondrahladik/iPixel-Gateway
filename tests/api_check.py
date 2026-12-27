"""Run non-mutating and invalid-input API checks against a physical gateway."""
import argparse
import base64
import getpass
import json
import os
import urllib.error
import urllib.request


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("url", help="e.g. http://ipixel-gateway.local")
    args = parser.parse_args()
    token = os.environ.get("IPIXEL_TOKEN") or getpass.getpass("Klíč brány: ")
    url = args.url.rstrip("/")

    def request(path, status, method="GET", body=None, auth=True):
        headers = {"Authorization": f"Bearer {token}"} if auth else {}
        if body is not None:
            headers["Content-Type"] = "application/json"
            body = json.dumps(body).encode()
        with_response = urllib.request.Request(url + path, data=body, headers=headers, method=method)
        try:
            response = urllib.request.urlopen(with_response, timeout=5)
        except urllib.error.HTTPError as error:
            response = error
        with response:
            result = json.load(response)
            assert response.code == status, (path, response.code, result)
            if status >= 400:
                assert result["error"]["code"] and result["error"]["message"]
            return result

    request("/api/status", 401, auth=False)
    request("/api/system/ota", 401, "POST", auth=False)
    request("/api/status", 200)
    request("/api/display", 200)
    preview = request("/api/display/framebuffer", 200)
    assert preview["width"] == 96 and preview["height"] == 16
    assert len(base64.b64decode(preview["data"], validate=True)) == 4608
    request("/api/display/brightness", 422, "POST", {"value": 101})
    request("/api/display/brightness", 422, "POST", {"value": "50"})
    request("/api/display/power", 422, "POST", {"on": 1})
    request("/api/ble/connect", 422, "POST", {"address": "invalid", "type": 0})
    request("/api/screens", 422, "POST", {"type": "future"})
    request("/api/playlist", 422, "PUT", {"repeat": True, "entries": [{"id": 0, "seconds": 0}]})
    request("/api/settings", 422, "PUT", {"tz": "Europe/Prague"})
    request("/api/system/factory-reset", 422, "POST", {"confirm": "invalid"})
    print("API brány: autentizace, framebuffer a chybové odpovědi v pořádku.")


if __name__ == "__main__":
    main()
