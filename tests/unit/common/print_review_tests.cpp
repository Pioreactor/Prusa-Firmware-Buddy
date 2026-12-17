#include <common/farm_name.hpp>
#include <catch2/catch_test_macros.hpp>
#include <common/print_review.hpp>

TEST_CASE("A review follows the completed job across a same-file reprint", "[print_review]") {
    print_review::Store store;
    store.begin();
    store.declare_count(6);
    buddy::CancelObject::State objects { .object_count = 6 };
    objects.cancelled_objects.set(4);
    store.finish({ .job_id = 7, .filename = "cap.bgcode" }, objects);
    REQUIRE_FALSE(store.confirm(6, 4));
    REQUIRE(store.for_job(7)->count == 5);
    const auto sent = store.confirm(7, 0);
    REQUIRE(sent);
    REQUIRE(sent->count == 0);
    REQUIRE(sent->job_id == 7);
    REQUIRE_FALSE(store.confirm(7, 3));
    store.begin();
    store.finish({ .job_id = 8, .filename = "cap.bgcode" }, objects);
    REQUIRE(store.for_job(8)->planned == 0);
    REQUIRE_FALSE(store.confirm(7, 1));
    store.begin(); // dismissed without confirmation
    REQUIRE_FALSE(store.confirm(8, 1));
    store.declare_count(4);
    store.declare_count(3);
    objects.object_count = 3;
    store.finish({ .job_id = 9 }, objects);
    REQUIRE(store.for_job(9)->planned == 0);
    REQUIRE(store.for_job(9)->maximum_good_count() == 65535);
    REQUIRE_FALSE(store.confirm(9, 65536));
    REQUIRE(store.confirm(9, 65535)->count == 65535);
}


TEST_CASE("A plan requires one in-range declaration and consistent cancellation data", "[print_review]") {
    print_review::Store store;
    buddy::CancelObject::State objects { .object_count = 5 };
    auto complete = [&](int declared) {
        store.begin();
        store.declare_count(declared);
        store.finish({ .job_id = 10 }, objects);
        return store.for_job(10).value();
    };
    REQUIRE(complete(5).count == 5);
    REQUIRE(complete(6).planned == 0);
    REQUIRE(complete(0).planned == 0);
    REQUIRE(complete(1025).planned == 0);
    objects.cancelled_objects.set(5);
    REQUIRE(complete(5).planned == 0);
    objects.cancelled_objects.reset();
    for (int i = 0; i < 5; ++i) {
        objects.cancelled_objects.set(i);
    }
    REQUIRE(complete(5).planned == 5);
    REQUIRE(complete(5).count == 0);
}

TEST_CASE("Filename quantity supplies the plan for the finished run", "[print_review]") {
    print_review::Store store;
    print_review::Result run { .job_id = 42, .filename = "fan-riser_qty50_mgmt-798.bgcode" };
    buddy::CancelObject::State objects {};
    store.begin();
    store.finish(run, objects);
    REQUIRE(store.for_job(42)->count == 50);
    objects.object_count = 50;
    objects.cancelled_objects.set(1).set(37);
    store.finish(run, objects);
    REQUIRE(store.for_job(42)->count == 48);
    REQUIRE(store.for_job(42)->maximum_good_count() == 50);
    REQUIRE_FALSE(store.confirm(42, 51));
    REQUIRE(store.confirm(42, 50)->count == 50);

    store.begin();
    run.job_id++;
    store.finish(run, {});
    REQUIRE(store.for_job(43)->count == 50);
    REQUIRE_FALSE(store.confirm(42, 48));

    objects.cancelled_objects.set(50);
    store.finish(run, objects);
    REQUIRE(store.for_job(43)->planned == 0);
    objects.cancelled_objects.reset();
    objects.object_count = 51;
    store.finish(run, objects);
    REQUIRE(store.for_job(43)->planned == 0);
    store.declare_count(51);
    store.finish(run, objects);
    REQUIRE(store.for_job(43)->planned == 0);

    REQUIRE(print_review::filename_quantity("part.rev2_qty50.gcode") == 50);
    for (auto name : { "cap_qty_mgmt-50.bgcode", "cap_qty0.bgcode", "cap_qty50x.bgcode",
             "cap_qty1025.bgcode", "cap_qty5_qty50.bgcode", "cap_mgmt-50.bgcode" }) {
        REQUIRE(print_review::filename_quantity(name) == 0);
    }
}

TEST_CASE("Aborts log final cancelled objects once and never allow inventory confirmation", "[print_review]") {
    print_review::Store store;
    store.begin(100);
    store.declare_count(6);
    buddy::CancelObject::State objects { .object_count = 6 };
    objects.cancelled_objects.set(1).set(1).set(2).set(4).reset(2);
    store.finish({ .job_id = 7, .aborted = true }, objects, 342);
    REQUIRE_FALSE(store.for_job(7));
    REQUIRE_FALSE(store.confirm(7, 0));
    REQUIRE_FALSE(store.take_report(6));
    const auto report = store.take_report(7);
    REQUIRE(report);
    REQUIRE(report->aborted);
    REQUIRE(report->planned == 6);
    REQUIRE(report->cancelled == 2);
    REQUIRE(report->filament_mm == 242);
    REQUIRE_FALSE(store.take_report(7));

    store.begin();
    store.finish({ .job_id = 8 }, objects);
    const auto finished = store.take_report(8);
    REQUIRE(finished);
    REQUIRE_FALSE(finished->aborted);
    REQUIRE(finished->planned == 0);
    REQUIRE(finished->cancelled == 2);
    REQUIRE(finished->filament_mm == -1);
    REQUIRE(store.confirm(8, 3)->cancelled == 2);
}

TEST_CASE("DNS hostnames become Local Connect names", "[print_review]") {
    char name[] = "coreone-01";
    print_review::normalize_printer_name(name);
    REQUIRE(std::string_view(name) == "COREONE_01");
    char xl[] = "XL-03";
    print_review::normalize_printer_name(xl);
    REQUIRE(std::string_view(xl) == "XL_03");
}

TEST_CASE("Cancellation reasons follow the final mask and never cross jobs", "[print_review]") {
    print_review::Store store;
    store.begin();
    store.changed(2, true, 0);
    store.prompt(2);
    store.changed(1023, true, 7);
    store.annotate(1);
    store.changed(5, true, 4);
    store.prompt(5);
    store.changed(5, false, 0);
    store.changed(5, true, 0);
    store.annotate(2);
    buddy::CancelObject::State state {};
    state.cancelled_objects.set(2).set(5).set(1023);
    store.finish({ .job_id = 13 }, state);
    print_review::ObjectReasons codes;
    REQUIRE(store.snapshot(13, codes));
    REQUIRE(codes[2] == '1');
    REQUIRE(codes[5] == '0');
    REQUIRE(codes[1023] == '7');
    REQUIRE(codes.back() == 0);
    REQUIRE(store.take_report(13)->cancelled == 3);
    store.begin();
    store.finish({ .job_id = 14 }, state);
    REQUIRE_FALSE(store.snapshot(13, codes));
    REQUIRE(store.snapshot(14, codes));
    REQUIRE(codes[2] == '0');
}
