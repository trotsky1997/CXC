// SPDX-License-Identifier: Apache-2.0
#include <string>
#ifdef CX_USE_HEADERS
#include <cx/async.hpp>
#include <cx/testing.hpp>
#include <cx/json.hpp>
#include <cx/net.hpp>
#include <cx/http.hpp>
#include <cx/process.hpp>
#else
import cx.async;
import cx.testing;
import cx.json;
import cx.net;
import cx.http;
import cx.process;
#endif

int main(int argc, char** argv)
{
	if (argc == 5)
		return argv[1][0] == 'a' && argv[1][1] == ' ' && argv[2][0] == 0 &&
		       argv[3][1] == '"' && argv[4][2] == '\\' ? 3 : 4;
	cx::testing::suite suite;
	cx::async::pool workers(2);
	suite.test("worker", [&](auto& t) {
		auto job = workers.submit([]{ return 6 * 7; });
		t.equal(job.get(), 42);
		auto bad = workers.submit([]() -> int { throw 99; });
		try
		{
			(void)bad.get();
			t.expect(false, "worker exception lost");
		}
		catch (int n)
		{
			t.equal(n, 99);
		}
	});
	suite.test("json", [](auto& t) {
		auto data = cx::json::parse(R"({"x":-91,"sub":["\ud83c\udf1f",3.25,18446744073709551615]})");
		t.expect(data && data->at("x").integer() == -91 && data->at("sub").at(0).string().size() == 4);
		if (data)
		{
			auto serialized = cx::json::stringify(*data);
			auto decoded = cx::json::parse(serialized);
			t.expect(decoded && cx::json::stringify(*decoded) == serialized);
		}
		t.expect(!cx::json::parse(R"({"a":1,"a":2})"));
		t.expect(!cx::json::parse(R"("\ud800")"));
		t.expect(!cx::json::parse("01") && !cx::json::parse("[0,]"));
		t.expect(!cx::json::parse("\x22\x80\x22"));
		t.expect(!cx::json::parse("18446744073709551616") && !cx::json::parse("1e10000"));
	});
	suite.test("process", [&](auto& t) {
		auto child = cx::process::run(argv[0], {"a b", "", "q\"t", "x \\"});
		t.expect(child && !child->success() && !child->signal && child->exit_code == 3);
		t.expect(!cx::process::run("./missing-child-of-cx-extension-test"));
	});
	suite.test("http", [&](auto& t) {
		auto server = cx::net::tcp_listener::loopback();
		if (!t.expect(bool(server)))
			return;
		auto client = cx::net::tcp_stream::connect("127.0.0.1", server->port());
		if (!t.expect(bool(client)))
			return;
		auto peer = server->accept();
		if (!t.expect(bool(peer)))
			return;
		t.expect(client->send_all("Q").has_value());
		char q{};
		auto received = peer->read_some(&q, 1);
		t.expect(received && *received == 1 && q == 'Q');
		auto send = workers.submit([&] {
			auto io = server->accept();
			if (!io || !io->io_timeout(3000))
				return false;
			char buffer[1024];
			auto count = io->read_some(buffer, sizeof(buffer));
			if (!count || !*count)
				return false;
			return io->send_all("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
			                    "2\r\ncx\r\n1\r\n!\r\n0\r\n\r\n").has_value();
		});
		auto reply = cx::http::get("127.0.0.1", server->port(), "/hello");
		t.expect(send.get() && reply && reply->ok() && reply->body.size() == 3 && reply->body[2] == '!');
		t.expect(!cx::http::get("127.0.0.1", server->port(), "/\r\nBad: header"));
		t.expect(!cx::http::parse_response("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nabcde"));
		t.expect(!cx::http::parse_response("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n"
		                                  "Content-Length: 3\r\n\r\nabc"));
		t.expect(!cx::http::parse_response("HTTP/1.1 200 OK\r\n\r\nlong", 2));
		auto no_content = cx::http::parse_response("HTTP/1.1 204 No Content\r\n\r\n");
		t.expect(no_content && no_content->status == 204 && no_content->body.empty());
	});
	workers.close();
	return suite.checks() >= 20 ? suite.result() : 2;
}
